## Test runner for the IR interchange format: for each `tests/ir/*.koir.json`, compare what the
## engine reports with the `.expect` file beside it.
##
## An `.expect` file has one line per expected finding, `CODE@LINE`; an empty file means the
## description must be clean. A single line `ERROR <text>` means the description must be
## refused, with a message that contains `<text>`.

import std/[os, strutils, algorithm]
import "../src/ir_json", "../src/analyze"

let dir = currentSourcePath().parentDir() / "ir"
var names: seq[string]
for _, path in walkDir(dir):
  if path.endsWith(".koir.json"): names.add path
names.sort()

var ran, failed = 0
for path in names:
  inc ran
  var expected: seq[string]
  for line in readFile(path[0 ..< path.len - ".koir.json".len] & ".expect").splitLines():
    if line.strip().len > 0: expected.add line.strip()
  var got: seq[string]
  try:
    for d in analyze(parseIrFile(path)): got.add d.code & "@" & $d.line
  except IrFormatError as e:
    got = @["ERROR " & e.msg]
  expected.sort()
  got.sort()
  let ok =
    if expected.len == 1 and expected[0].startsWith("ERROR "):
      got.len == 1 and got[0].startsWith("ERROR ") and expected[0]["ERROR ".len .. ^1] in got[0]
    else: expected == got
  if ok: echo "PASS  ", extractFilename(path)
  else:
    inc failed
    echo "FAIL  ", extractFilename(path)
    echo "  expected: ", expected
    echo "  got:      ", got

echo "---"
echo ran - failed, "/", ran, " passed"
if failed > 0: quit(1)
