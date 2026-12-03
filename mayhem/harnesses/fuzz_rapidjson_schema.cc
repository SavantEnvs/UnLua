// LuaRapidjson DOM side: rapidjson.Document():parse, JSON Pointer get, stringify, and the JSON Schema
// compiler + validator (Document.cpp, Schema.cpp). Input = schema JSON NUL document JSON NUL pointer.
#include "fuzz_common.h"

static const char kDriver[] = R"LUA(
local json, data = ...
local parts = {}
for p in (data .. "\0"):gmatch("([^\0]*)\0") do parts[#parts + 1] = p end
local schema, doc, ptr = parts[1] or "", parts[2] or "", parts[3] or ""
local d = json.Document()
local ok = pcall(d.parse, d, doc)
if ok then
  pcall(d.stringify, d)
  pcall(d.stringify, d, {pretty = true})
end
local ok2, sd = pcall(json.SchemaDocument, schema)
if ok2 and sd then
  local ok3, v = pcall(json.SchemaValidator, sd)
  if ok3 and v then pcall(v.validate, v, d) end
end
-- Pointer lookup last: Document:get skips Pointer::IsValid() (Document.cpp:98), so an invalid pointer
-- aborts on RAPIDJSON_ASSERT; running it after the schema code keeps that code reachable for every input.
if ok then pcall(d.get, d, ptr) end
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  luaL_requiref(L, "rapidjson", luaopen_rapidjson, 0);
  (void)fz::run_driver(L, kDriver, 1, data, size);
  lua_close(L);
  return 0;
}
