// LuaProtobuf (Plugins/UnLuaExtensions/LuaProtobuf/Source/src/pb.cpp + pb.h): pb.load(descriptor), the
// FileDescriptorSet parser that builds pb's type database, then walks it (pb.types/pb.fields/pb.type/
// pb.enum/pb.defaults) and decodes the input's tail with every attacker-defined message type.
// Input = u16 little-endian descriptor length, descriptor bytes, message bytes.
#include "fuzz_common.h"

static const char kDriver[] = R"LUA(
local pb, data = ...
local n = (data:byte(1) or 0) + 256 * (data:byte(2) or 0)
local desc, msg = data:sub(3, 2 + n), data:sub(3 + n)
local ok = pcall(pb.load, desc)
if not ok then return end
local names = {}
for name, basename, kind in pb.types() do
  names[#names + 1] = name
  pcall(pb.type, name)
  if kind == "enum" then pcall(pb.enum, name, 0) end
  for fname, number, ftype, default, label in pb.fields(name) do
    pcall(pb.field, name, fname)
  end
  pcall(pb.defaults, name)
  if #names > 64 then break end
end
for _, name in ipairs(names) do
  local ok2, t = pcall(pb.decode, name, msg)
  if ok2 and type(t) == "table" then pcall(pb.encode, name, t) end
end
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  luaL_requiref(L, "pb", luaopen_pb, 0);
  (void)fz::run_driver(L, kDriver, 1, data, size);
  lua_close(L);
  return 0;
}
