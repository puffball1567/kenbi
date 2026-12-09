## koichiro's version, read from koichiro.nimble at compile time so every place that reports it agrees
## with the package.
import std/strutils

const koichiroVersion* = block:
  var v = ""
  for line in staticRead("../koichiro.nimble").splitLines:
    let l = line.strip
    if l.startsWith("version") and '"' in l:
      v = l.split('"')[1]
      break
  doAssert v.len > 0, "koichiro.nimble declares no version"
  v
