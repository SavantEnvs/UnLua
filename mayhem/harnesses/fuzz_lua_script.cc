// Vendored Lua 5.4.4 (Plugins/UnLua/Source/ThirdParty/Lua/lua-5.4.4): the path UnLua uses to load
// game scripts (luaL_loadbufferx). Input = Lua source text; it is compiled (llex/lparser/lcode) and,
// if it compiles, run in a sandboxed state (no io/os/package/debug, no load/dump: binary chunks are
// unsafe by Lua's own design). Memory and instruction budgets come from fuzz_common.h.
#include "fuzz_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  lua_State *L = fz::new_state();
  if (L == nullptr) return 0;
  if (luaL_loadbufferx(L, reinterpret_cast<const char *>(data), size, "=fuzz", "t") == LUA_OK)
    (void)lua_pcall(L, 0, 0, 0);
  lua_close(L);
  return 0;
}
