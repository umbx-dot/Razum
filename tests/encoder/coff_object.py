import struct


def read_coff_object(path):
    image = path.read_bytes()
    machine, count, _, symbols, symbol_count, optional = struct.unpack_from("<HHIIIH", image)
    assert machine == 0x8664 and optional == 0
    strings = symbols + 18 * symbol_count
    strings_size, = struct.unpack_from("<I", image, strings)
    assert strings + strings_size == len(image)
    sections = []
    for index in range(count):
        header = struct.unpack_from("<8s8xIII4xH2xI", image, 20 + 40 * index)
        name = header[0].rstrip(bytes(1))
        if name.startswith(b"/"):
            offset = strings + int(name[1:])
            name = image[offset:image.index(0, offset)]
        sections.append((name.decode("ascii"), *header[1:]))
    return image, sections, symbols, symbol_count, strings
