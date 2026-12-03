// LuaProtobuf low-level API that pb.decode does not use: pb.slice (format-string driven unpack,
// enter/leave of nested length-delimited views), pb.buffer (pack), pb.conv and pb.fromhex/tohex.
// Input = 1 length byte (mod 16), that many format characters, then the payload.
#include "fuzz_common.h"

static const char kDriver[] = R"LUA(
local pb, slice, buffer, conv, data = ...
local k = (data:byte(1) or 0) % 16
local fmt = data:sub(2, 1 + k)
local payload = data:sub(2 + k)
local s = slice.new(payload)
local r = table.pack(pcall(s.unpack, s, fmt))
if r[1] then
  pcall(buffer.pack, fmt, table.unpack(r, 2, r.n))
  local b = buffer.new()
  pcall(b.pack, b, fmt, table.unpack(r, 2, r.n))
  pcall(b.result, b)
  pcall(b.tohex, b)
end
for _ = 1, 8 do
  if not pcall(s.enter, s) then break end
  pcall(s.unpack, s, "v")
end
for _ = 1, 8 do if not pcall(s.leave, s) then break end end
pcall(slice.unpack, payload, "@" .. fmt)
pcall(pb.fromhex, payload)
pcall(pb.tohex, payload)
local v = payload:len()
pcall(conv.encode_sint32, v); pcall(conv.decode_sint32, v)
pcall(conv.encode_sint64, v); pcall(conv.decode_sint64, v)
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  luaL_requiref(L, "pb", luaopen_pb, 0);
  luaL_requiref(L, "pb.slice", luaopen_pb_slice, 0);
  luaL_requiref(L, "pb.buffer", luaopen_pb_buffer, 0);
  luaL_requiref(L, "pb.conv", luaopen_pb_conv, 0);
  (void)fz::run_driver(L, kDriver, 4, data, size);
  lua_close(L);
  return 0;
}
