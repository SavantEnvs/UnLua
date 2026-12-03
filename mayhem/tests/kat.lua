-- Known-answer tests for the code the fuzz targets reach. Each line printed is "<name>=<value>";
-- test.sh compares every line with mayhem/tests/kat.expected. Run by unlua_host (build.sh builds it).
local desc_file = ...
local function out(name, v) io.write(name, "=", tostring(v), "\n") end
local function hex(s) return (s:gsub(".", function(c) return string.format("%02x", c:byte()) end)) end

-- vendored Lua 5.4.4 VM
out("lua.arith", 7 // 2 .. "," .. 7 % 3 .. "," .. 2 ^ 10 .. "," .. (1 << 62))
out("lua.string", ("hello world"):gsub("o", "0") .. "," .. string.format("%5.2f|%x", 3.14159, 255))
out("lua.pack", hex(string.pack("<i4 s1 d", -2, "ab", 1.5)))
out("lua.utf8", utf8.len("h\u{e9}llo") .. "," .. utf8.char(0x4e2d, 0x6587))
local t = {5, 3, 9, 1}; table.sort(t); out("lua.sort", table.concat(t, ","))
local co = coroutine.wrap(function(a) local b = coroutine.yield(a + 1); return b * 2 end)
out("lua.coroutine", co(1) .. "," .. co(21))
local fn = load("return function(x) return x * x end")()
out("lua.load", fn(12))

-- LuaSocket mime.core
local mime = require "mime.core"
out("mime.b64", (mime.b64("hello world")))
out("mime.unb64", (mime.unb64("aGVsbG8gd29ybGQ=")))
out("mime.qp", (mime.qp("caf\xe9 = ok")))
out("mime.unqp", hex((mime.unqp("caf=E9 =3D ok"))))
out("mime.wrp", hex((mime.wrp(0, ("x"):rep(10), 4))))
out("mime.eol", hex((mime.eol(0, "a\nb\r\nc\r", "\r\n"))))
out("mime.dot", hex((mime.dot(2, ".a\r\n.b"))))

-- LuaRapidjson
local json = require "rapidjson"
out("json.roundtrip", json.encode(json.decode('{"a":[1,2.5,"x",true,null]}'), {sort_keys = true}))
out("json.decode", json.decode('[1,{"k":"v\\u00e9"}]')[2].k)
out("json.pretty", hex(json.encode({b = 1, a = {2, 3}}, {pretty = true, sort_keys = true})))
local d = json.Document(); d:parse('{"x":{"y":[10,20,30]}}')
out("json.pointer", d:get("/x/y/1"))
local sd = json.SchemaDocument('{"type":"object","required":["n"],"properties":{"n":{"type":"integer"}}}')
local v = json.SchemaValidator(sd)
local good = json.Document(); good:parse('{"n":3}')
local bad = json.Document(); bad:parse('{"n":"three"}')
out("json.schema", tostring(v:validate(good)) .. "," .. tostring((v:validate(bad))))

-- LuaProtobuf (schema: mayhem/harnesses/fuzz.proto, compiled by build.sh)
local pb = require "pb"
local f = assert(io.open(desc_file, "rb")); assert(pb.load(f:read("a"))); f:close()
local msg = {i32 = -5, u64 = 300, s32 = -2, str = "hi", color = "BLUE", packed_i32 = {1, 2, 3},
             inner = {a = 7, s = "in"}, m1 = {k = 9}, o_db = 2.5}
local bytes = pb.encode("fz.Msg", msg)
-- (whole-message bytes depend on Lua's randomized table order, so pin single-field encodings)
out("pb.encode", hex(pb.encode("fz.Msg", {i32 = -5})) .. "," .. hex(pb.encode("fz.Msg", {packed_i32 = {1, 2, 3}}))
    .. "," .. hex(pb.encode("fz.Msg", {inner = {a = 7}})) .. "," .. hex(pb.encode("fz.Msg", {s64 = -9})))
local back = pb.decode("fz.Msg", bytes)
out("pb.decode", table.concat({back.i32, back.u64, back.s32, back.str, back.color, back.inner.a,
                               back.inner.s, back.m1.k, back.o_db, table.concat(back.packed_i32, ":")}, ","))
out("pb.hex", pb.tohex("\1\255") .. "," .. hex(pb.fromhex("01ff")))
local slice = require "pb.slice"
out("pb.slice", table.concat({slice.new("\x08\x96\x01"):unpack("vv")}, ","))
local buffer = require "pb.buffer"
out("pb.buffer", hex(buffer.pack("vds", 150, 1, "ab")))
