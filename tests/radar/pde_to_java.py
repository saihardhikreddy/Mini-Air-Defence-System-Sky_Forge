"""Turn Sky_Forge_Radar.pde into a Java class the way Processing's preprocessor does, for the
few features the sketch uses: imports go first, the rest becomes the body of a PApplet
subclass, decimal literals become floats, and int(x) becomes parseInt(x)."""
import re
import sys

src, dest = sys.argv[1], sys.argv[2]
imports, body = [], []
for line in open(src, encoding="utf-8"):
    (imports if line.startswith("import ") else body).append(line)
code = "".join(body)
code = re.sub(r"(?<![\w.])(\d+\.\d+)(?![\w.])", r"\1f", code)
code = re.sub(r"(?<![\w.])int\(", "parseInt(", code)
with open(dest, "w", encoding="utf-8") as out:
    out.write("".join(imports) + "import processing.core.*;\n\n")
    out.write("public class Sky_Forge_Radar extends PApplet {\n" + code + "\n}\n")
