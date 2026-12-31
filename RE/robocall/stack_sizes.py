import gdb
import re

# Get list of functions
output = gdb.execute("info functions", to_string=True)
functions = []
for line in output.splitlines():
    match = re.match(r"0x[0-9a-fA-F]+ <([^>]+)>:", line)
    if match:
        functions.append(match.group(1))

# Analyze each function
for func in functions:
    try:
        disasm = gdb.execute(f"disassemble {func}", to_string=True)
        size = 0
        for line in disasm.splitlines():
            if "sub" in line and "%rsp" in line:
                match = re.search(r"sub\s+\$0x([0-9a-fA-F]+),%rsp", line)
                if match:
                    size += int(match.group(1), 16)
            if "push" in line:
                size += 8  # Assume 8 bytes per push on x86_64
        print(f"Function: {func}, Stack Frame Size: {size} bytes")
    except gdb.error:
        print(f"Function: {func}, Error: Could not disassemble")
end
