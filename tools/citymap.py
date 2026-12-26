#!/usr/bin/env python3
"""Reads, writes and draws the maps of Pizza Connection 2 (Isokarten/*.iso).

  citymap.py verify GAME_DIR                 read and write every map, compare with the original
  citymap.py info GAME_DIR MAP               size, objects and path networks of one map
  citymap.py draw GAME_DIR CITY OUT.png      picture of a city, with --paths also its networks (needs Pillow, numpy)

The format is described in docs/reverse-engineering.md. Works on the user's own copy of the game and never writes to it.
"""
import collections
import io
import pathlib
import struct
import sys

STRING_FILL = b"\xcd"  # the original files have leftovers of memory behind strings, the game ignores them
NODE = struct.Struct("<BhBB3i8hB")
TILE = struct.Struct("<Iihiiiii4s")


class Reader:
    def __init__(self, data):
        self.data, self.position = data, 0

    def raw(self, size):
        value = self.data[self.position : self.position + size]
        if len(value) != size:
            raise ValueError("unexpected end of file")
        self.position += size
        return value

    def unpack(self, layout):
        return struct.unpack(layout, self.raw(struct.calcsize(layout)))

    def number(self):
        return self.unpack("<i")[0]

    def string(self, size):
        return self.raw(size).split(b"\0")[0].decode("cp1252")


def pack_string(text, size):
    return (text.encode("cp1252") + b"\0").ljust(size, STRING_FILL)


class Map:
    """tiles: cell -> dict, networks: footpaths and car lanes as lists of nodes."""

    def __init__(self, data):
        reader = Reader(data)
        self.head = reader.unpack("<8I")
        _, self.short, self.cell_width, self.cell_height, _, _, self.columns, self.rows = self.head
        self.view = reader.unpack("<2i")
        self.limits = reader.unpack("<4i")
        self.rest = reader.unpack("<6i")
        self.background = reader.string(30)
        self.unused = reader.raw(6)
        counts = reader.unpack("<2i")
        self.networks = [[self._read_node(reader) for _ in range(count)] for count in counts]
        self.tiles, cell = {}, 0
        while cell < self.columns * self.rows:
            if reader.unpack("<I")[0] == 1:  # run of empty cells
                cell += reader.number()
                continue
            reader.position -= 4
            self.tiles[cell] = self._read_tile(reader)
            cell += 1
        self.tail = reader.raw(len(data) - reader.position)
        if self.tail != b"\0\0\0\0":
            raise ValueError("unknown data at the end")

    @staticmethod
    def _read_node(reader):
        a, number, b, c, cell, x, y, *rest = NODE.unpack(reader.raw(NODE.size))
        return {"number": number, "cell": cell, "x": x, "y": y, "links": rest[:8], "unknown": (a, b, c, rest[8])}

    def _read_tile(self, reader):
        fields = TILE.unpack(reader.raw(TILE.size))
        tile = {"cell": fields[1], "crossing": fields[3] == 0, "fields": fields}
        for layer in ("ground", "object"):
            number = reader.number()
            tile[layer] = None if number < 0 else (number, "" if self.short else reader.string(50))
        return tile

    def pack(self):
        out = [struct.pack("<8I", *self.head), struct.pack("<2i4i6i", *self.view, *self.limits, *self.rest)]
        out += [pack_string(self.background, 30), self.unused, struct.pack("<2i", *map(len, self.networks))]
        for network in self.networks:
            for node in network:
                a, b, c, d = node["unknown"]
                out.append(NODE.pack(a, node["number"], b, c, node["cell"], node["x"], node["y"], *node["links"], d))
        cell = 0
        for next_cell in sorted(self.tiles):
            if next_cell > cell:
                out.append(struct.pack("<2I", 1, next_cell - cell))
            tile = self.tiles[next_cell]
            out.append(TILE.pack(*tile["fields"]))
            for layer in ("ground", "object"):
                out.append(struct.pack("<i", tile[layer][0] if tile[layer] else -1))
                if tile[layer] and not self.short:
                    out.append(pack_string(tile[layer][1], 50))
            cell = next_cell + 1
        if cell < self.columns * self.rows:
            out.append(struct.pack("<2I", 1, self.columns * self.rows - cell))
        return b"".join(out) + self.tail

    def put(self, column, row, number, name):
        """Places an object, replacing the one that stands there."""
        cell = row * self.columns + column
        fields = (0, cell, -1, -1, 0, 0, 0, -1, bytes(4))
        self.tiles[cell] = {"cell": cell, "crossing": False, "fields": fields, "ground": None, "object": (number, name)}

    def world(self, cell):
        column, row = cell % self.columns, cell // self.columns
        return (self.rows - row + column) * self.cell_width // 2, (row + column) * self.cell_height // 2


class Archive:
    """A .pak file, see src/pak.c."""

    def __init__(self, path):
        self.file = open(path, "rb")
        size, _, scrambled = struct.unpack_from("<3I", self.file.read(0x6C), 0x60)
        table = self.file.read(size)
        if scrambled:
            table = bytes(((byte - i) & 255) ^ 0xAA for i, byte in enumerate(table))
        count = struct.unpack_from("<I", table)[0]
        self.entries = {}
        for i in range(count):
            _, length, offset, name = struct.unpack_from("<Q3I", table, 4 + i * 20)
            start = 4 + count * 20 + name
            text = table[start : table.index(b"\0", start)].decode("cp1252")
            self.entries[text.lower()] = (offset, length)

    def read(self, name):
        offset, length = self.entries[name.lower()]
        self.file.seek(0x6C + offset)
        return self.file.read(length)


def read_objects(archive):
    """The object database: list of (name, animations)."""
    reader = Reader(archive.read("isodaten\\isodaten.idx"))
    objects = []
    for _ in range(reader.number()):
        reader.raw(1)
        name = reader.string(50)
        *_, animations = reader.unpack("<4I")  # three flags: sprite exists for the other zoom levels
        objects.append((name, [(reader.raw(4), reader.string(15), reader.string(50)) for _ in range(animations)]))
    return objects


def sprite_image(data):
    import numpy
    from PIL import Image

    size = struct.unpack_from("<I", data)[0]
    width, height, x, y = struct.unpack_from("<2H2h", data, 7)
    canvas_width, canvas_height = struct.unpack_from("<2H", data, 19)
    key, position = data[29], 33
    palette = numpy.frombuffer(data[33 + size : 33 + size + 768], "uint8").reshape(256, 3)[:, ::-1]
    pixels = numpy.zeros((height, width, 4), "uint8")
    for row in range(height):
        column = 0
        while column < width:
            if data[position] == key:
                column += data[position + 1]
                position += 2
            else:
                pixels[row, column] = (*palette[data[position]], 255)
                column, position = column + 1, position + 1
    return Image.fromarray(pixels, "RGBA"), x, y, canvas_width, canvas_height


def draw(game, city, paths):
    from PIL import Image, ImageDraw

    archive = Archive(game / "Resources" / "iso.pak")
    city_map = Map((game / "Isokarten" / f"{city.capitalize()}.iso").read_bytes())
    picture = Image.open(io.BytesIO(archive.read(f"backgrounds\\{city}.tga"))).convert("RGB")
    left, top = city_map.limits[0] + 256, city_map.limits[1] + 128
    sprites = {}
    for cell in sorted(city_map.tiles):
        if not city_map.tiles[cell]["object"]:
            continue
        name = city_map.tiles[cell]["object"][1]
        if name not in sprites:
            sprites[name] = sprite_image(archive.read("isodaten\\sprites\\" + name))
        image, offset_x, offset_y, width, height = sprites[name]
        x, y = city_map.world(cell)
        x += (city_map.cell_width - width) // 2
        if width > city_map.cell_width:
            y += 3 * city_map.cell_height - height
        picture.paste(image, (x + offset_x - left, y + offset_y - top), image)
    if paths:
        pen = ImageDraw.Draw(picture)
        for network, colour in zip(city_map.networks, ("lime", "red")):
            places = [(node["x"] - left, node["y"] - top) for node in network]
            for node, place in zip(network, places):
                for link in node["links"]:
                    if link >= 0:
                        pen.line([place, places[link]], fill=colour, width=3)
        for cell, tile in city_map.tiles.items():
            if tile["crossing"]:
                x, y = city_map.world(cell)
                x, y = x - left, y - top + city_map.cell_height  # the ground is one cell lower
                pen.polygon([(x + 32, y), (x + 64, y + 16), (x + 32, y + 32), (x, y + 16)], outline="yellow", width=3)
    return picture


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("verify", "info", "draw"):
        sys.exit(__doc__)
    command, game, arguments = sys.argv[1], pathlib.Path(sys.argv[2]), [a for a in sys.argv[3:] if a != "--paths"]
    if command == "verify":
        failed = 0
        for path in sorted((game / "Isokarten").glob("*.iso")):
            data = path.read_bytes()
            written = Map(data).pack()
            good = len(written) == len(data) and Map(written).pack() == written  # same length, stable content
            failed += not good
            print("ok  " if good else "FAIL", path.name)
        sys.exit(failed > 0)
    if command == "info":
        city_map = Map((game / "Isokarten" / f"{arguments[0]}.iso").read_bytes())
        names = collections.Counter(tile["object"][1] for tile in city_map.tiles.values() if tile["object"])
        print(f"{city_map.columns}x{city_map.rows} cells of {city_map.cell_width}x{city_map.cell_height}")
        print(f"{len(city_map.networks[0])} footpath nodes, {len(city_map.networks[1])} car nodes")
        print(f"{sum(tile['crossing'] for tile in city_map.tiles.values())} crossing cells")
        for name, count in names.most_common():
            print(f"{count:5} {name}")
    if command == "draw":
        draw(game, arguments[0].lower(), "--paths" in sys.argv).save(arguments[1])


if __name__ == "__main__":
    main()
