// LuaRapidjson (Plugins/UnLuaExtensions/LuaRapidjson): rapidjson.decode(input) — the SAX Reader into
// the Lua table builder (values.cpp) — then rapidjson.encode of the result, plain and pretty/sorted.
#include "fuzz_common.h"

static const char kDriver[] = R"LUA(
local json, data = ...
local ok, v = pcall(json.decode, data)
if ok and v ~= nil then
  pcall(json.encode, v)
  pcall(json.encode, v, {pretty = true, sort_keys = true})
end
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  luaL_requiref(L, "rapidjson", luaopen_rapidjson, 0);
  (void)fz::run_driver(L, kDriver, 1, data, size);
  lua_close(L);
  return 0;
}
