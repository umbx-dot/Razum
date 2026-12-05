import struct


def read_elf_sections(path):
    image = path.read_bytes()
    assert image[:7] == b"\x7fELF\x02\x01\x01"
    table, = struct.unpack_from("<Q", image, 40)
    entry_size, count, string_index = struct.unpack_from("<HHH", image, 58)
    sections = [struct.unpack_from("<IIQQQQIIQQ", image, table + entry_size * index)
                for index in range(count)]

    def contents(section):
        return image[section[4]:section[4] + section[5]]

    strings = contents(sections[string_index])
    names = [strings[section[0]:strings.index(0, section[0])].decode("ascii") for section in sections]
    return sections, names, contents
