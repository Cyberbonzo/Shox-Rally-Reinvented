"""Apply the reversible Max money view to European Shox generated C++."""
import argparse
import re
from pathlib import Path


# Basic-block labels in SLES-51144. Gameplay reads a projected bank for shop
# eligibility, purchases, wagers and the text in the garage. Leave save/load
# and memory-copy routines unchanged. Career writes are held while enabled.
SITES = {
    "unit_0056.cpp": {
        "0025A43C": (("ld32", 21),),
        "0025AAA0": (("ld32", 2),),
    },
    "unit_0057.cpp": {
        "0025DD50": (("ld32", 17),),
        "0025DDBC": (("st32", 17),),
        "0025FA48": (("ld32", 17),),
        "0025FA8C": (("st32", 17),),
        "0025F198": (("ld32", 2),),
    },
    "unit_0058.cpp": {
        "00260B60": (("ld32", 16), ("st32", 16)),
        "00260E34": (("ld32", 17), ("st32", 17)),
        "00261080": (("ld32", 16), ("st32", 16)),
    },
}


def patch(directory):
    outputs = []
    for name, sites in SITES.items():
        path = directory / name
        original = path.read_text(encoding="utf-8")
        source = original
        include = '#include "shox_wallet.hpp"'
        if include not in source:
            anchor = '#include "units.hpp"'
            if source.count(anchor) != 1:
                raise ValueError(f"Unexpected includes in {name}")
            source = source.replace(anchor, anchor + "\n" + include)
        for label, operations in sites.items():
            match = re.search(rf"^L_{label}:\n.*?(?=^L_[0-9A-F]+:|\Z)", source, re.M | re.S)
            if not match:
                raise ValueError(f"Missing guest block {label}")
            block = match.group()
            offset = "- 17952u" if label == "0025F198" else "+ 72u"
            for operation, register in operations:
                address = f"((c.r[{register}].w[0] {offset})"
                old = operation + address
                new = ("shox_wallet::read" if operation == "ld32" else "shox_wallet::write") + address
                if block.count(new) == 1 and old not in block:
                    continue
                if block.count(old) != 1 or new in block:
                    raise ValueError(f"Unexpected {operation} at {label}")
                block = block.replace(old, new)
            source = source[:match.start()] + block + source[match.end():]
        if source != original:
            outputs.append((path, source))
    for path, source in outputs:
        path.write_text(source, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    patch(parser.parse_args().directory)
