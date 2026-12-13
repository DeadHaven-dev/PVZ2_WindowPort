"""Import the title resource from the local, verified expansion for the launcher."""
from pathlib import Path
import sys

from worlds import WorldImport


def export_banner(obb, output):
    resources = WorldImport(obb, output.parent)
    title = resources.sprites("MainMenu_Background", 1536)["IMAGE_MAINMENU_BACKGROUND"]
    temp = output.with_suffix(".tmp")
    title.save(temp, "PNG", compress_level=2)
    temp.replace(output)


if __name__ == "__main__":
    export_banner(Path(sys.argv[1]), Path(sys.argv[2]))
