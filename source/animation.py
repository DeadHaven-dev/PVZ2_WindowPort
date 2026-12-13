"""Read PopCap PAM v6 timelines and pack individually addressable frames for Windows."""
import io
import math
import struct
import ctypes
import hashlib
from dataclasses import dataclass, replace

import numpy as np
from PIL import Image


# Board-space transform shared by the renderer, projectile contacts and face anchors.
WALKER_ZOOM = .98
WALKER_FOOT = 42
WALKER_CONTACT = (WALKER_ZOOM, WALKER_FOOT, -21, 15)


class FramePacker:
    """Store independently decodable, premultiplied BGRA frames in an RCDATA clip."""
    def __init__(self):
        self.api = ctypes.WinDLL("cabinet", use_last_error=True)
        self.handle = ctypes.c_void_p()
        if not self.api.CreateCompressor(4, None, ctypes.byref(self.handle)):  # XPRESS_HUFF
            raise ctypes.WinError(ctypes.get_last_error())

    def close(self):
        self.api.CloseCompressor(self.handle)

    def compress(self, tile):
        bgra = np.array(tile, dtype=np.uint16)[:, :, [2, 1, 0, 3]]
        bgra[:, :, :3] = (bgra[:, :, :3] * bgra[:, :, 3:4] + 127) // 255
        data = bgra.astype(np.uint8).tobytes()
        size = ctypes.c_size_t()
        self.api.Compress(self.handle, data, ctypes.c_size_t(len(data)), None, ctypes.c_size_t(0), ctypes.byref(size))
        if not size.value:
            raise ctypes.WinError(ctypes.get_last_error())
        result = ctypes.create_string_buffer(size.value)
        if not self.api.Compress(self.handle, data, ctypes.c_size_t(len(data)), result, size, ctypes.byref(size)):
            raise ctypes.WinError(ctypes.get_last_error())
        return result.raw[:size.value]


def matrix(a=1, c=0, b=0, d=1, x=0, y=0):
    return np.array([[a, c, x], [b, d, y], [0, 0, 1]], dtype=float)


@dataclass
class Layer:
    nested: bool
    resource: int
    start: int
    transform: np.ndarray
    name: str
    alpha: float = 1.0
    tint: tuple = (255, 255, 255)
    subframe: int = 0
    speed: float = 1.0
    slot: int = 0


class Animation:
    def __init__(self, data):
        self.stream = io.BytesIO(data)
        if self.values("II") != (0xbaf01954, 6):
            raise ValueError("Expected PopCap animation v6")
        self.fps, *_ = self.values("BhhHH")
        self.images = []
        for _ in range(self.number("H")):
            resource = self.string().split("|")[-1]
            w, h, a, c, b, d, x, y = self.values("hhiiiihh")
            scale = 20 * 65536
            self.images.append((resource, w, h, matrix(a/scale, c/scale, b/scale, d/scale, x/20, y/20)))
        self.sprites = [self.sprite() for _ in range(self.number("H"))]
        if self.number("B") != 1:
            raise ValueError("Missing main animation")
        self.main = self.sprite()
        if self.stream.read(1):
            raise ValueError("Unexpected trailing PAM data")

    def values(self, fmt):
        fmt = "<" + fmt
        return struct.unpack(fmt, self.stream.read(struct.calcsize(fmt)))

    def number(self, fmt):
        return self.values(fmt)[0]

    def string(self):
        return self.stream.read(self.number("H")).decode("utf8")

    def count(self):
        n = self.number("B")
        return self.number("H") if n == 255 else n

    def layer_id(self, flags, mask):
        index = flags & mask
        return self.number("I") if index == mask else index

    def sprite(self):
        name = self.string()
        self.string()
        _, count, _, _ = self.values("iHhh")
        layers, labels, frames = {}, {}, []
        self.commands = {}
        self.samples = []
        for frame in range(count):
            flags = self.number("B")
            if flags & 1:
                for _ in range(self.count()):
                    del layers[self.layer_id(self.number("H"), 2047)]
            if flags & 2:
                for _ in range(self.count()):
                    options = self.number("H")
                    index = self.layer_id(options, 2047)
                    resource = self.count()
                    preload = self.number("h") if options & 8192 else 0
                    instance = self.string() if options & 4096 else ""
                    speed = self.number("i") / 65536 if options & 2048 else 1
                    layers[index] = Layer(bool(options & 32768), resource, frame, matrix(),
                                          instance, subframe=preload, speed=speed, slot=index)
            if flags & 4:
                for _ in range(self.count()):
                    options = self.number("H")
                    index = self.layer_id(options, 1023)
                    transform = matrix()
                    if options & 4096:
                        transform = matrix(*(n/65536 for n in self.values("iiii")))
                    elif options & 16384:
                        angle = self.number("h") / 1000
                        transform = matrix(math.cos(angle), -math.sin(angle), math.sin(angle), math.cos(angle))
                    x, y = self.values("ii" if options & 2048 else "hh")
                    transform[:2, 2] = [x/20, y/20]
                    if options & 32768:
                        self.values("hhhh")
                    layer = replace(layers[index], transform=transform)
                    if options & 8192:
                        r,g,b,a = self.values("BBBB")
                        layer.tint = (r,g,b)
                        layer.alpha = a / 255
                    if options & 1024:
                        layer.subframe = self.number("h")
                        layer.start = frame
                    layers[index] = layer
            if flags & 8:
                labels[self.string()] = frame
            if flags & 32:
                for _ in range(self.number("B")):
                    command, argument = self.string(), self.string()
                    if command=="PlaySample":self.samples.append((frame,argument))
                    self.commands.setdefault(command, []).append(frame)
            frames.append([layers[i] for i in sorted(layers)])
        return name, labels, frames

    def parts(self, sprite, frame, transform, alpha=1.0, hidden=(), tint=None):
        _, _, frames = sprite
        frame %= len(frames)
        for layer in frames[frame]:
            combined = transform @ layer.transform
            opacity = alpha * layer.alpha
            if opacity <= 0 or layer.name in hidden:
                continue
            # The layer color modulates the full subtree. In particular,
            # several plants use a pale mask with a black tint for their eyes.
            color = tint
            if tint is not None and layer.tint != (255,255,255):
                color = tuple((p*c+127)//255 for p,c in zip(tint,layer.tint))
            if layer.nested:
                child = self.sprites[layer.resource]
                if child[0] in hidden:
                    continue
                sub = int((frame - layer.start) * layer.speed) + layer.subframe
                yield from self.parts(child, sub, combined, opacity, hidden, color)
            else:
                resource, w, h, image_transform = self.images[layer.resource]
                values = resource, w, h, combined @ image_transform, opacity
                yield values if tint is None else (*values, color)

    def clip(self, label, sprites, height, hidden=(), registration=None, still=False, crop=None, contacts=None, canvas=None):
        """Bake every authored frame using a common origin and address identical images once."""
        labels, frames = self.main[1:]
        first = labels[label]
        end = min((n for n in labels.values() if n > first), default=len(frames))
        poses, colored = [], {}
        minimum, maximum = np.full(2, np.inf), np.full(2, -np.inf)
        for frame in range(first, end):
            pose = []
            for key, w, h, transform, alpha, tint in self.parts(self.main, frame, matrix(), hidden=hidden, tint=(255,255,255)):
                if abs(np.linalg.det(transform)) < 1e-7:
                    continue
                sprite = sprites[key]
                if tint != (255,255,255):
                    if (key,tint) not in colored:
                        lut = [(x*c+127)//255 for c in (*tint,255) for x in range(256)]
                        colored[key,tint] = sprite.point(lut)
                    sprite = colored[key,tint]
                corners = transform @ np.array([[0,w,0,w], [0,0,h,h], [1,1,1,1]])
                minimum = np.minimum(minimum, corners[:2].min(axis=1))
                maximum = np.maximum(maximum, corners[:2].max(axis=1))
                texcoords = matrix(a=w/sprite.width, d=h/sprite.height)
                pose.append((sprite, transform @ texcoords, alpha, corners[:2]))
            poses.append(pose)
        if canvas is not None:
            # A full-screen animation can send particles well past its stage.
            minimum, maximum = np.zeros(2), np.array(canvas, dtype=float)
        if registration is None:
            scale = (height-2) / (maximum[1] - minimum[1])
            registration = (scale, (minimum[0]+maximum[0])/2, maximum[1])
        scale, center, foot = registration
        if crop:
            # Coordinates relative to the common foot pivot. Narrative actors live
            # against a screen edge, so offscreen animation never needs decoding.
            left, right, bottom = crop
            minimum[0] = max(minimum[0], center + left / scale)
            maximum[0] = min(maximum[0], center + right / scale)
            maximum[1] = min(maximum[1], foot + bottom / scale)
        width = math.ceil((maximum[0]-minimum[0])*scale)+2
        height = round((maximum[1]-minimum[1])*scale, 8)
        height = math.ceil(height)+2
        pivot_x = 1+(center-minimum[0])*scale
        pivot_y = 1+(foot-minimum[1])*scale
        target = matrix(a=scale, d=scale, x=1-minimum[0]*scale, y=1-minimum[1]*scale)
        order, offsets, payload, seen = [], [0], bytearray(), {}
        packer = FramePacker()
        try:
            for pose in poses:
                tile = Image.new("RGBA", (width, height))
                for img, transform, alpha, corners in pose:
                    inv = np.linalg.inv(target @ transform)
                    size, dest = tile.size, (0,0)
                    if width*height > 150000:
                        # Large dialogue frames contain many small moving parts.
                        # Resample only the rectangle occupied by this layer.
                        pixels = (corners-minimum[:,None])*scale+1
                        x,y = np.maximum(0, np.floor(pixels.min(axis=1)).astype(int)-2)
                        r,b = np.minimum(tile.size, np.ceil(pixels.max(axis=1)).astype(int)+2)
                        if r<=x or b<=y:continue
                        size,dest = (int(r-x),int(b-y)), (int(x),int(y))
                        inv[:2,2] += inv[:2,:2] @ dest
                    part = img.transform(size, Image.Transform.AFFINE, inv[:2].ravel(),
                                         Image.Resampling.BICUBIC)
                    if alpha < 1:
                        part.putalpha(part.getchannel("A").point(lambda p: round(p*alpha)))
                    tile.alpha_composite(part, dest)
                if still:
                    return tile
                if contacts is not None:
                    offsets_out, zoom, foot_y, pea_y, radius = contacts
                    # Front edge of a round pea touching the opaque pose.
                    # Store one offset per timeline frame, including repeats.
                    y, x = np.nonzero(np.asarray(tile.getchannel("A")) >= 112)
                    dy = (y + .5 - pivot_y)*zoom + foot_y - pea_y
                    band = np.abs(dy) < radius
                    edge = (x[band] - pivot_x)*zoom + radius - np.sqrt(radius**2 - dy[band]**2)
                    offsets_out.append(round(float(edge.min())))
                digest = hashlib.sha256(tile.tobytes()).digest()
                if digest not in seen:
                    seen[digest] = len(seen)
                    payload.extend(packer.compress(tile))
                    offsets.append(len(payload))
                order.append(seen[digest])
        finally:
            packer.close()
        header = [width, height, self.fps, len(order), len(seen), *order, *offsets]
        return struct.pack("<ff", pivot_x, pivot_y) + struct.pack(f"<{len(header)}I", *header) + payload, len(order), registration
