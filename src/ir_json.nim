## The IR interchange format: a JSON description of functions in koichiro's own terms, for front
## ends that are not part of koichiro. A front end for another language translates its checked
## program into this form and koichiro analyses it exactly as it analyses what the C/C++ front
## end lowers — the engine reads only the IR.
##
## The format is EXPERIMENTAL (`schemaVersion` 0) and covers ownership only: allocation, release,
## use, copies, moves, returns, branches and loops, with the `@mem` / `@frees` / `@borrows` /
## `@owns` declarations. It is specified in `docs/ir_interchange.md`.
##
## Reading is strict. A version this reader does not know, a member it does not know, a missing
## member or a value of the wrong type is an error and nothing is analysed: a description
## koichiro only partly understands must not come out as a clean result. What the front end
## could not translate is said in the file with the `unsupported` operation, which the engine
## reports.

import std/[json, tables, sets, strutils]
import ir

type IrFormatError* = object of CatchableError

const irSchemaVersion* = 0

proc isIrFile*(path: string): bool =
  path.toLowerAscii.endsWith(".koir.json")

proc fail(where, msg: string) {.noreturn.} =
  raise newException(IrFormatError, where & ": " & msg)

proc kindName(k: JsonNodeKind): string =
  case k
  of JNull: "null"
  of JBool: "a boolean"
  of JInt: "an integer"
  of JFloat: "a number"
  of JString: "a string"
  of JObject: "an object"
  of JArray: "an array"

proc members(n: JsonNode, where: string, required, optional: openArray[string]) =
  ## `n` is an object with every `required` member and no member outside the two lists.
  if n.kind != JObject: fail(where, "expected an object, found " & kindName(n.kind))
  for key in n.keys:
    if key notin required and key notin optional:
      fail(where, "unknown member '" & key & "'")
  for key in required:
    if key notin n: fail(where, "missing member '" & key & "'")

proc str(n: JsonNode, key, where: string): string =
  if n[key].kind != JString:
    fail(where, "'" & key & "' must be a string, found " & kindName(n[key].kind))
  result = n[key].getStr
  if result.len == 0: fail(where, "'" & key & "' must not be empty")

proc num(n: JsonNode, key, where: string): int =
  if n[key].kind != JInt:
    fail(where, "'" & key & "' must be an integer, found " & kindName(n[key].kind))
  n[key].getInt

proc flag(n: JsonNode, key, where: string): bool =
  if key notin n: return false
  if n[key].kind != JBool:
    fail(where, "'" & key & "' must be true or false, found " & kindName(n[key].kind))
  n[key].getBool

proc list(n: JsonNode, key, where: string): seq[JsonNode] =
  if key notin n: return
  if n[key].kind != JArray:
    fail(where, "'" & key & "' must be an array, found " & kindName(n[key].kind))
  n[key].elems

proc names(n: JsonNode, key, where: string): seq[string] =
  for e in list(n, key, where):
    if e.kind != JString or e.getStr.len == 0:
      fail(where, "'" & key & "' must be an array of non-empty strings")
    result.add e.getStr

type Scope = object
  fn: string                    ## the function being read: variables are its own
  where: string

proc variable(sc: Scope, n: JsonNode, key, where: string): tuple[disp, key: string] =
  ## A variable is a name, or `{ "name": …, "id": … }` where two variables of one function
  ## share a name (shadowing): `name` is what messages show, `id` tells them apart.
  let v = n[key]
  var disp, id: string
  case v.kind
  of JString:
    disp = v.getStr
    id = disp
  of JObject:
    members(v, where & "." & key, ["name", "id"], [])
    disp = str(v, "name", where & "." & key)
    id = str(v, "id", where & "." & key)
  else:
    fail(where, "'" & key & "' must be a variable: a name, or { \"name\", \"id\" }")
  if disp.len == 0: fail(where, "'" & key & "' must not be empty")
  (disp, "ir:" & sc.fn & ":" & id)

proc instr(ik: InstrKind, line: int, a = "", aKey = "", b = "", bKey = ""): Stmt =
  Stmt(line: line, kind: stInstr, ik: ik, a: a, aKey: aKey, b: b, bKey: bKey)

proc body(sc: Scope, prog: Program, nodes: seq[JsonNode], where: string): seq[Stmt]

proc statement(sc: Scope, prog: Program, n: JsonNode, where: string): Stmt =
  if n.kind != JObject: fail(where, "expected an object, found " & kindName(n.kind))
  if "op" notin n: fail(where, "missing member 'op'")
  let op = str(n, "op", where)
  let w = where & " (" & op & ")"
  case op
  of "alloc":
    members(n, w, ["op", "line", "var", "resource"], [])
    let v = sc.variable(n, "var", w)
    let res = str(n, "resource", w)
    if res notin prog.resources:
      fail(w, "resource '" & res & "' is not declared in 'resources'")
    result = instr(ikAlloc, num(n, "line", w), v.disp, v.key, res)
  of "copy":
    members(n, w, ["op", "line", "dst", "src"], [])
    let d = sc.variable(n, "dst", w)
    let s = sc.variable(n, "src", w)
    result = instr(ikCopy, num(n, "line", w), d.disp, d.key, s.disp, s.key)
  of "use":
    members(n, w, ["op", "line", "var"], [])
    let v = sc.variable(n, "var", w)
    result = instr(ikUse, num(n, "line", w), v.disp, v.key)
  of "free":
    members(n, w, ["op", "line", "var"], ["by"])
    let v = sc.variable(n, "var", w)
    result = instr(ikFree, num(n, "line", w), v.disp, v.key,
                   (if "by" in n: str(n, "by", w) else: ""))
  of "move":
    members(n, w, ["op", "line", "var"], [])
    let v = sc.variable(n, "var", w)
    result = instr(ikMove, num(n, "line", w), v.disp, v.key)
  of "return":
    members(n, w, ["op", "line"], ["var"])
    if "var" in n:
      let v = sc.variable(n, "var", w)
      result = instr(ikReturn, num(n, "line", w), v.disp, v.key)
    else:
      result = instr(ikReturn, num(n, "line", w))
  of "unsupported":
    members(n, w, ["op", "line", "what"], [])
    result = instr(ikUnsupportedConstruct, num(n, "line", w), str(n, "what", w))
  of "if":
    members(n, w, ["op", "line"], ["then", "else", "nullTest"])
    result = Stmt(line: num(n, "line", w), kind: stIf)
    result.thenBody = sc.body(prog, list(n, "then", w), w & ".then")
    result.elseBody = sc.body(prog, list(n, "else", w), w & ".else")
    if "nullTest" in n:
      let t = n["nullTest"]
      members(t, w & ".nullTest", ["var", "nonNullIn"], [])
      let v = sc.variable(t, "var", w & ".nullTest")
      let side = str(t, "nonNullIn", w & ".nullTest")
      if side notin ["then", "else"]:
        fail(w & ".nullTest", "'nonNullIn' must be \"then\" or \"else\"")
      result.condKey = v.key
      result.condDisp = v.disp
      result.condThenNonNull = side == "then"
  of "loop":
    members(n, w, ["op", "line", "body"], ["atLeastOnce"])
    result = Stmt(line: num(n, "line", w), kind: stLoop)
    result.loopBody = sc.body(prog, list(n, "body", w), w & ".body")
    result.doWhile = flag(n, "atLeastOnce", w)
  else:
    fail(where, "unknown operation '" & op & "'")

proc body(sc: Scope, prog: Program, nodes: seq[JsonNode], where: string): seq[Stmt] =
  for i, n in nodes:
    result.add sc.statement(prog, n, where & "[" & $i & "]")

proc parseIr*(text, path: string): Program =
  ## The program an interchange file describes. `path` is the file's own path, the source file
  ## when the description names none.
  const top = "top level"
  var root: JsonNode
  try: root = parseJson(text)
  except JsonParsingError as e: fail(top, "not valid JSON: " & e.msg)
  except ValueError as e: fail(top, "not valid JSON: " & e.msg)
  if root.kind != JObject: fail(top, "expected an object at the top level")
  if "schemaVersion" notin root: fail(top, "missing member 'schemaVersion'")
  let version = num(root, "schemaVersion", top)
  if version != irSchemaVersion:
    fail(top, "schemaVersion " & $version & " is not supported (this koichiro reads " &
               $irSchemaVersion & ")")
  members(root, top, ["schemaVersion", "functions"],
          ["language", "file", "adopted", "resources"])
  if "language" in root: discard str(root, "language", top)
  let source = (if "file" in root: str(root, "file", top) else: path)

  result.resources = initTable[string, Resource]()
  for i, r in list(root, "resources", top):
    let w = "resources[" & $i & "]"
    members(r, w, ["name", "free"], ["alloc", "line"])
    var res = Resource(name: str(r, "name", w))
    if res.name in result.resources: fail(w, "resource '" & res.name & "' is declared twice")
    res.freeIds = names(r, "free", w)
    if res.freeIds.len == 0: fail(w, "'free' must name at least one release")
    res.freeId = res.freeIds[0]
    res.allocIds = names(r, "alloc", w)
    if "line" in r: res.declLine = num(r, "line", w)
    result.resources[res.name] = res

  if flag(root, "adopted", top):
    result.allCovered = true
    result.hasKoichiroMarker = true

  var seen: HashSet[string]
  for i, f in list(root, "functions", top):
    let w0 = "functions[" & $i & "]"
    members(f, w0, ["name", "line", "body"], ["params", "ownsReturn", "adopted", "calls"])
    var fn = Func(name: str(f, "name", w0), file: source, line: num(f, "line", w0))
    let w = "function '" & fn.name & "'"
    if fn.name in seen: fail(w, "defined twice")
    seen.incl fn.name
    let sc = Scope(fn: fn.name, where: w)
    for j, p in list(f, "params", w):
      let wp = w & ": params[" & $j & "]"
      members(p, wp, ["var", "contract"], [])
      let v = sc.variable(p, "var", wp)
      case str(p, "contract", wp)
      of "frees":
        fn.body.add instr(ikObligation, fn.line, v.disp, v.key)
        fn.freesParams.add (v.key, v.disp)
      of "borrows":
        fn.body.add instr(ikBorrow, fn.line, v.disp, v.key)
      else:
        fail(wp, "'contract' must be \"frees\" or \"borrows\"")
    fn.ownsReturn = flag(f, "ownsReturn", w)
    for j, c in list(f, "calls", w):
      let wc = w & ": calls[" & $j & "]"
      members(c, wc, ["callee", "line", "kind"], [])
      var edge = CallEdge(callee: str(c, "callee", wc), line: num(c, "line", wc))
      case str(c, "kind", wc)
      of "known": edge.kind = ckKnown
      of "contracted": edge.kind = ckContracted
      else: fail(wc, "'kind' must be \"known\" or \"contracted\"")
      fn.calls.add edge
    fn.body.add sc.body(result, list(f, "body", w), w & ": body")
    if flag(f, "adopted", w):
      result.coveredFuncs.incl fn.name
      result.hasKoichiroMarker = true
    result.funcs.add fn

proc parseIrFile*(path: string): Program =
  parseIr(readFile(path), path)

proc irSourceFile*(prog: Program, path: string): string =
  ## The source file the description is about: what findings are reported against.
  for fn in prog.funcs:
    if fn.file.len > 0: return fn.file
  path
