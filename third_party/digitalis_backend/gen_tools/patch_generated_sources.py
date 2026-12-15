#!/usr/bin/env python3
"""Post-process gen_lir.py --sources output for the vendored fork.

The generated concrete MachineInsn classes share their names with the
generated DeviceInsnInfo tag templates; the fork keeps the former in
berberis::x86_64::machine_ir_insns (see machine_ir_insns.h). Qualify the
out-of-line method definitions and include that wrapper after the regular
backend header.
"""

import re
import sys

WRAPPER = 'berberis/backend/x86_64/machine_ir_insns.h'
INCLUDES = ('berberis/backend/x86_64/code_emit.h',
            'berberis/backend/x86_64/code_debug.h')


def patch(path):
    with open(path) as f:
        lines = f.readlines()
    out = []
    added = False
    for line in lines:
        out.append(line)
        if not added and any(('"%s"' % inc) in line for inc in INCLUDES):
            out.append('#include "%s"\n' % WRAPPER)
            added = True
    text = ''.join(out)
    text = re.sub(r'^(void|std::string) ([A-Za-z_][A-Za-z0-9_]*)::',
                  r'\1 machine_ir_insns::\2::', text, flags=re.MULTILINE)
    with open(path, 'w') as f:
        f.write(text)


if __name__ == '__main__':
    for name in sys.argv[1:]:
        patch(name)
