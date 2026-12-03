// Shared setup for the UnLua extension harnesses: a fresh lua_State per input, with a capped
// allocator and an instruction budget so a single input cannot exhaust memory or loop forever
// inside the Lua driver code. Both limits are deterministic (bytes / VM instructions), not timers;
// hitting one raises an ordinary Lua error, which the driver's pcall reports and the harness ignores.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "lua.hpp"

// Engine-independent UnLua extensions (C linkage, see pb.h PB_NS_BEGIN and rapidjson.cpp).
extern "C" int luaopen_pb(lua_State *L);
extern "C" int luaopen_pb_slice(lua_State *L);
extern "C" int luaopen_pb_buffer(lua_State *L);
extern "C" int luaopen_pb_conv(lua_State *L);
extern "C" int luaopen_rapidjson(lua_State *L);
namespace UnLuaExtensions { namespace LuaSocket { int luaopen_mime_core(lua_State *L); } }

namespace fz {

static const size_t kMemCap = 256u << 20;   // bytes a single input may hold live in the VM
static const int kInsnCap = 2000000;        // VM instructions a single input may execute

struct Budget { size_t used; long insns; };
static Budget g_budget;

static void *capped_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
  Budget *b = static_cast<Budget *>(ud);
  if (ptr == nullptr) osize = 0;
  if (nsize == 0) { b->used -= osize; free(ptr); return nullptr; }
  if (nsize > osize && b->used + (nsize - osize) > kMemCap) return nullptr;  // Lua: "not enough memory"
  void *p = realloc(ptr, nsize);
  if (p != nullptr) b->used = b->used - osize + nsize;
  return p;
}

static void count_hook(lua_State *L, lua_Debug *) {
  g_budget.insns += 1000;
  if (g_budget.insns > kInsnCap) luaL_error(L, "instruction budget exhausted");
}

// Opens only libraries that cannot touch files, processes or native code: base (minus
// dofile/loadfile/load/print), string (minus dump), table, math, utf8, coroutine.
static lua_State *new_state() {
  g_budget.used = 0;
  g_budget.insns = 0;
  lua_State *L = lua_newstate(capped_alloc, &g_budget);
  if (L == nullptr) return nullptr;
  luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
  luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
  luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
  luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
  luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
  luaL_requiref(L, LUA_COLIBNAME, luaopen_coroutine, 1);
  lua_settop(L, 0);
  static const char *const kDrop[] = {"dofile", "loadfile", "load", "print", nullptr};
  for (const char *const *n = kDrop; *n; ++n) { lua_pushnil(L); lua_setglobal(L, *n); }
  lua_getglobal(L, "string"); lua_pushnil(L); lua_setfield(L, -2, "dump"); lua_pop(L, 1);
  lua_sethook(L, count_hook, LUA_MASKCOUNT, 1000);
  return L;
}

// Loads the fixed Lua driver `src`, then calls it as driver(<module results...>, data).
// The modules are pushed by the caller with luaL_requiref before calling this.
static int run_driver(lua_State *L, const char *src, int nargs, const uint8_t *data, size_t size) {
  if (luaL_loadbufferx(L, src, strlen(src), "=driver", "t") != LUA_OK) abort();  // driver is ours
  lua_insert(L, -(nargs + 1));
  lua_pushlstring(L, reinterpret_cast<const char *>(data), size);
  return lua_pcall(L, nargs + 1, 0, 0);
}

}  // namespace fz
