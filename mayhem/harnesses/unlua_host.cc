// Plain (unsanitized) Lua 5.4.4 interpreter with the UnLua extensions preloaded: used by build.sh to
// compile mayhem/harnesses/fuzz.proto with the bundled protoc.lua, and by test.sh to run the
// known-answer tests in mayhem/tests/kat.lua. Usage: unlua_host <script.lua> [args...]
#include <cstdio>
#include "lua.hpp"

extern "C" int luaopen_pb(lua_State *L);
extern "C" int luaopen_pb_slice(lua_State *L);
extern "C" int luaopen_pb_buffer(lua_State *L);
extern "C" int luaopen_pb_conv(lua_State *L);
extern "C" int luaopen_pb_io(lua_State *L);
extern "C" int luaopen_rapidjson(lua_State *L);
namespace UnLuaExtensions { namespace LuaSocket { int luaopen_mime_core(lua_State *L); } }

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: %s script.lua [args...]\n", argv[0]); return 2; }
  lua_State *L = luaL_newstate();
  luaL_openlibs(L);
  luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
  const struct { const char *n; lua_CFunction f; } mods[] = {
      {"pb", luaopen_pb}, {"pb.slice", luaopen_pb_slice}, {"pb.buffer", luaopen_pb_buffer},
      {"pb.conv", luaopen_pb_conv}, {"pb.io", luaopen_pb_io}, {"rapidjson", luaopen_rapidjson},
      {"mime.core", UnLuaExtensions::LuaSocket::luaopen_mime_core}};
  for (const auto &m : mods) { lua_pushcfunction(L, m.f); lua_setfield(L, -2, m.n); }
  lua_pop(L, 1);
  lua_createtable(L, argc, 0);
  for (int i = 1; i < argc; ++i) { lua_pushstring(L, argv[i]); lua_rawseti(L, -2, i - 1); }
  lua_setglobal(L, "arg");
  if (luaL_loadfile(L, argv[1]) != LUA_OK) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
  for (int i = 2; i < argc; ++i) lua_pushstring(L, argv[i]);
  if (lua_pcall(L, argc - 2, 0, 0) != LUA_OK) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
  lua_close(L);
  return 0;
}
