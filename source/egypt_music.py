"""Read Egypt's three Wwise switch trees and render their additional music layers."""
import io
import struct
import subprocess
import wave
import numpy as np
from soundbank import media


def compile_score(game, nodes, decoder):
    def data(key):
        return nodes[key][1]

    def u(d, offset):
        return struct.unpack_from("<I", d, offset)[0]

    def ms(d, offset):
        return struct.unpack_from("<d", d, offset)[0]

    def tracks(segment):
        return [k for k, (t, b) in nodes.items()
                if t == 11 and struct.pack("<I", k) in data(segment)]

    def marks(segment):
        obj = data(segment)
        return tuple(ms(obj, obj.index(struct.pack("<I", marker)) + 4)
                     for marker in (0x0298df12, 0x5bbbd648))

    def emit(name, value):
        game.header.append(f"constexpr double {name}={value:.12g};")

    def tree(key, label):
        obj = data(key)
        pos = obj.index(b"\xff\0\0\0\0")
        bpm, beats, denom = struct.unpack_from("<fBB", obj, pos - 6)
        assert denom == 4
        emit(label+"Grid", ms(obj, pos - 22)/1000)
        emit(label+"Bar", 60*beats/bpm)
        rules = {}
        for i in range(u(obj, pos + 5)):
            at = pos + 9 + 62*i
            source_count, source, target_count, target, duration, curve, offset, sync = struct.unpack_from("<8I", obj, at)
            assert source_count == target_count == 1 and duration == offset
            rules[target] = (source, duration/1000, curve, sync)
        return rules

    egypt = tree(532479553, "path")
    for k, name in [(489177086, "gameStart"), (651831694, "huge"), (718971069, "final"),
                    (95255213, "victory"), (648109421, "loss")]:
        source, fade, curve, sync = egypt[k]
        assert (source, sync) == ((518081901, 4) if name == "gameStart" else (0xffffffff, 2))
        emit(name+"Fade", fade)
        game.header.append(f"constexpr int {name}Curve={curve};")
    for key, label in [(413441553, "miniA"), (911607048, "miniB")]:
        source, fade, curve, sync = tree(key, label)[0xffffffff]
        assert sync == 1 and source == 0xffffffff
        emit(label+"Fade", fade)
    for key, label in [(807074104, "chooseShort"), (361103847, "chooseLong"),
                       (630614148, "miniA"), (465312718, "miniB"), (86516383, "path"),
                       (910668263, "waveHit"), (245025995, "waveFirst"), (677737164, "waveSecond")]:
        enter, leave = marks(key)
        emit(label+"Span", (leave-enter)/1000)
        emit(label+"Entry", enter)
        emit(label+"Exit", leave)
    # HugeWave_2 uses a different attack and the same continuous loop
    # with the second segment first. Keep a separate DirectSound cursor.
    alternate = data(501123750)
    assert bytes.fromhex("80e073bb")+struct.pack("<I",501123750) in data(532479553)
    assert egypt[501123750] == egypt[651831694]
    assert [u(alternate,n) for n in (186,238,264)] == [45201929,425412930,806249966]
    for normal, second in ((245025995,806249966),(677737164,425412930)):
        a, = tracks(normal)
        b, = tracks(second)
        assert u(data(a),12) == u(data(b),12)
        assert marks(normal) == marks(second) and marks(normal)[0] == 0
    assert marks(910668263) == marks(518858173) == marks(45201929)
    assert marks(245025995) == marks(348546213) and marks(677737164) == marks(501784084)
    names = []
    for key, label in [(687283701, "miniA"), (476266341, "miniB")]:
        enter, leave = marks(key)
        track, = tracks(key)
        assert enter == 0 and ms(data(track), 41) == 0
        # PreGame repeats the opening bars. The switch to GameStart
        # uses a different branch even though its WEM is the same.
        wem = u(data(track),12)
        branch = u(data(key),6)
        tree_data = data(u(data(branch),6))
        assert bytes.fromhex("563d4815")+struct.pack("<I",branch) in tree_data
        output = io.BytesIO()
        with wave.open(str(game.folder/f"levelWem{wem}.wav"),"rb") as raw, wave.open(output,"wb") as dst:
            dst.setparams(raw.getparams())
            dst.writeframes(raw.readframes(round(leave*raw.getframerate()/1000)))
        names.append(game.embed(label+"Select",".wav",output.getvalue()))

    clips = {}
    for group in ("Music_MainPath_Egypt","Music_MiniGame_A_Egypt","Music_MiniGame_B_Egypt"):
        for key in game.bundle.entries(group):
            if key.endswith(".BNK"):
                clips.update(media(game.bundle.file(group, key)))

    def extract(wem):
        src = game.folder/f"music{wem}.wem"
        dst = src.with_suffix(".wav")
        src.write_bytes(clips[wem])
        subprocess.run([decoder, "-i", "-o", str(dst), str(src)], check=True, stdout=subprocess.DEVNULL)
        return dst.read_bytes()

    for segment, name in [(174669402,"miniAWin"), (201731637,"miniBWin")]:
        track, = tracks(segment)
        parent = data(u(data(segment),6))
        assert bytes.fromhex("67beb83a")+struct.pack("<I", segment) in parent
        names.append(game.embed(name, ".wav", extract(u(data(track),12))))

    # The huge and final wave playlists start with a separate nine-track
    # segment. Its last echoes overlap the loop. Bake only this layer, so
    # starting another loop or toggling the music cannot replay the attack.
    with wave.open(io.BytesIO(extract(48184945)), "rb") as pcm:
        rate = pcm.getframerate()
        assert pcm.getsampwidth() == 2 and pcm.getnchannels() == 2
        samples = np.frombuffer(pcm.readframes(pcm.getnframes()),"<i2").reshape(-1,2)

    def render(segment):
        origin, _ = marks(segment)
        mix = np.zeros((rate*5,2))
        used = 0
        for num in tracks(segment):
            obj = data(num)
            if u(obj,12) != 48184945:
                continue
            assert u(obj,29) == 1
            start, trim, end_trim, duration = struct.unpack_from("<4d", obj,41)
            curves = {}
            head = 81
            for _ in range(u(obj,77)):
                kind, count = struct.unpack_from("<II",obj,head+4)
                head += 12
                curves[kind] = list(struct.iter_unpack("<ffI", obj[head:head+count*12]))
                head += count*12
            assert u(obj,head+6) == segment
            db = struct.unpack_from("<f",obj,head+14)[0] if obj[head+12] else 0
            offset = round((start+trim-origin)*rate/1000)
            assert offset >= 0
            block = samples[round(trim*rate/1000):round((duration+end_trim)*rate/1000)].astype(float)
            t = np.arange(len(block))/rate
            for kind, points in curves.items():
                x, y, _ = zip(*points)
                val = np.interp(t,x,y)
                if kind == 0:
                    block *= (1+val[:,None])**2
                elif kind == 1:
                    # Approximate the Wwise low-pass parameter with a
                    # sliding one-pole cutoff in the two ending accents.
                    alpha = 1-np.exp(-2*np.pi*20000*np.exp2(-val/10)/rate)
                    for i in range(1,len(block)):
                        block[i] = block[i-1]+alpha[i]*(block[i]-block[i-1])
                elif kind in (2,3):
                    block *= np.sin(np.pi*.5*val[:,None])
            mix[offset:offset+len(block)] += block * 10**(db/20)
            used = max(used,offset+len(block))
        assert used
        return mix[:used]

    for segment,name in ((910668263,"waveAccent"),(45201929,"secondWaveAccent"),(518858173,"finalAccent"),(95255213,"victoryAccent"),(648109421,"lossAccent")):
        mix = render(segment)
        peak = np.max(np.abs(mix))
        scale = max(1, peak/32767)
        emit(name+"Gain", 2000*np.log10(scale))
        output = io.BytesIO()
        with wave.open(output,"wb") as dst:
            dst.setparams((2,2,rate,0,"NONE",""))
            dst.writeframes(np.rint(mix/scale).astype("<i2").tobytes())
        names.append(game.embed(name,".wav",output.getvalue()))
    return names

