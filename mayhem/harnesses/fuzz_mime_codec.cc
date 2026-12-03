// LuaSocket mime.core (Plugins/UnLuaExtensions/LuaSocket/Source/src/mime.cpp): base64 and
// quoted-printable encoders/decoders with carry-over state, line wrapping, EOL normalisation and
// SMTP dot-stuffing. Byte 0 picks the codec, byte 1 is its small integer argument; the rest is split
// in two chunks, fed as f(a, b) and then flushed with f(carry, nil), the way mime.lua's filters do.
#include "fuzz_common.h"

static const char kDriver[] = R"LUA(
local mime, data = ...
local sel = (data:byte(1) or 0) % 8
local n = data:byte(2) or 0
local body = data:sub(3)
local h = #body // 2
local a, b = body:sub(1, h), body:sub(h + 1)
local function two(f, ...)
  local ok, y, x = pcall(f, a, b, ...)
  if ok then pcall(f, x, nil, ...) end
end
if sel == 0 then two(mime.b64)
elseif sel == 1 then two(mime.unb64)
elseif sel == 2 then two(mime.qp, n % 2 == 0 and "\r\n" or "\n")
elseif sel == 3 then two(mime.unqp)
elseif sel == 4 then
  local ok, y, l = pcall(mime.qpwrp, n % 80, a, 76)
  if ok then pcall(mime.qpwrp, l, b, n) ; pcall(mime.qpwrp, l, nil, n) end
elseif sel == 5 then
  local ok, y, l = pcall(mime.wrp, n % 80, a, 76)
  if ok then pcall(mime.wrp, l, b, n) ; pcall(mime.wrp, l, nil, n) end
elseif sel == 6 then
  local ok, y, c = pcall(mime.eol, n, a, n % 2 == 0 and "\r\n" or "\n")
  if ok then pcall(mime.eol, c, b, "\r\n") ; pcall(mime.eol, c, nil) end
else
  local ok, y, s = pcall(mime.dot, n % 3, a)
  if ok then pcall(mime.dot, s, b) ; pcall(mime.dot, s, nil) end
end
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  luaL_requiref(L, "mime.core", UnLuaExtensions::LuaSocket::luaopen_mime_core, 0);
  (void)fz::run_driver(L, kDriver, 1, data, size);
  lua_close(L);
  return 0;
}
