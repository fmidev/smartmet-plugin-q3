/*
 * WRAP.CPP                          Copyright (c) 2010, Ilmatieteen laitos
 *
 * Lua sandboxing
 */
#include "Wrap.hpp"
#include "Tools.h"
#include "LuaNew.h"
#include "LogTools.h"
#include "Lua.h"
#include "RequestResponse.hpp"
// L_ASSERT etc.

#include <macgyver/Cancellation.h>
#include <map>
#include <sstream>
#include <string>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include "Q3Engine.h"
#include "RegTools.h"

using namespace std;

// SECURITY: 'os' and 'debug' are deliberately NOT opened here in full.
//
// Opening them via 'luaopen_os'/'luaopen_debug' registers the complete tables
// into both the global environment AND 'package.loaded'. Even though
// 'prepare.lua' replaces the *global* 'os'/'debug' with restricted versions,
// the full tables stayed reachable through 'require("os")' / 'require("debug")'
// (which read from 'package.loaded'), giving an unauthenticated caller
// 'os.execute', 'os.getenv', 'debug.getregistry', ... i.e. remote code
// execution. They are now opened only long enough to harvest a handful of safe
// functions, after which the full tables are dropped from every reachable
// location (see restrict_dangerous_libs()).
//
static const luaL_Reg stdlibs[] = {
    {"", luaopen_base},                 // 'print' etc. and 'coroutine.*'
    {LUA_LOADLIBNAME, luaopen_package}, // 'require' and 'package.*'
    {LUA_TABLIBNAME, luaopen_table},    // 'table.*'
    {LUA_STRLIBNAME, luaopen_string},   // 'string.*'
    {LUA_MATHLIBNAME, luaopen_math},    // 'math.*'
    {nullptr, nullptr}};

// Whitelisted members of the 'os' library. Everything else ('execute',
// 'getenv', 'remove', 'rename', 'exit', 'tmpname', ...) is intentionally left
// out.
//
static const char *const os_whitelist[] = {"clock", "date", "difftime", "time",
                                           nullptr};

// Whitelisted members of the 'debug' library. Only 'getinfo' is kept (some
// extension modules use it and it is harmless). 'traceback' is captured
// separately for internal error reporting but is NOT exposed to scripts.
//
static const char *const debug_whitelist[] = {"getinfo", nullptr};

namespace
{
/*
 * Build a new table on top of the stack containing only the whitelisted named
 * fields copied from the table at 'src_index'. Missing fields are skipped.
 */
void copy_whitelisted(lua_State *L, int src_index,
                             const char *const names[]) {
  src_index = (src_index < 0) ? lua_gettop(L) + 1 + src_index : src_index;
  lua_newtable(L); // [.. new]
  for (const char *const *n = names; *n; ++n) {
    lua_getfield(L, src_index, *n); // [.. new field]
    if (lua_isnil(L, -1))
      lua_pop(L, 1); // field not present; skip
    else
      lua_setfield(L, -2, *n); // new[name] = field
  }
}

/*
 * package.loaded[name] = <value on top of stack>. Pops the value.
 *
 * Setting 'package.loaded' is what actually neutralizes 'require(name)', which
 * resolves modules through that table (the Lua registry '_LOADED').
 */
void set_package_loaded(lua_State *L, const char *name) {
  lua_getglobal(L, "package");   // [val][package]
  lua_getfield(L, -1, "loaded"); // [val][package][loaded]
  lua_pushvalue(L, -3);          // [val][package][loaded][val]
  lua_setfield(L, -2, name);     // loaded[name] = val
  lua_pop(L, 3);                 // pop loaded, package, val
}

/*const*/ void *REGISTRY_KEY_HOOK =
    (void *)LuaWrapper::my_hook; // unique key

// registry[REGISTRY_KEY_MEMLIMIT] = kilobytes   Memory limit checked by the
// hook when the Lua allocator cannot be replaced
int memlimit_key_anchor = 0;
void *REGISTRY_KEY_MEMLIMIT = &memlimit_key_anchor; // unique key

void *probe_alloc(void * /* ud */, void *ptr, size_t /* osize */,
                  size_t nsize) {
  if (nsize == 0) {
    free(ptr);
    return nullptr;
  }
  return realloc(ptr, nsize);
}

/*
 * 64-bit LuaJIT built without LJ_GC64 (the x86-64 default up to 2.1.0-beta3,
 * i.e. RHEL8) must allocate from the low 2 GB itself: its 'lua_newstate()'
 * prints "Must use luaL_newstate() for 64 bit target" and returns nullptr.
 * Probe once whether a custom allocator can be used at all.
 */
bool custom_allocator_supported() {
  static const bool supported = [] {
    lua_State *L = lua_newstate(probe_alloc, nullptr);
    if (L)
      lua_close(L);
    else
      fprintf(stderr,
              "q3: this LuaJIT does not support custom allocators, enforcing "
              "memory_limit_mb from the instruction count hook instead\n");
    return L != nullptr;
  }();
  return supported;
}
}  // namespace

/*---=== LuaWrapper ===---
 */

/*
 * Lua allocator which enforces a memory budget for the session. Returning
 * nullptr makes Lua raise a "not enough memory" error (LUA_ERRMEM).
 */
void *LuaWrapper::budget_alloc(void *ud, void *ptr, size_t osize,
                               size_t nsize) {
  auto *b = static_cast<MemoryBudget *>(ud);
  const size_t old = (ptr ? osize : 0);

  if (nsize == 0) {
    free(ptr);
    b->used -= old;
    return nullptr;
  }

  if (b->limit > 0 && nsize > old && nsize - old > b->limit - b->used)
    return nullptr;

  void *p = realloc(ptr, nsize);
  if (p)
    b->used = b->used - old + nsize;
  return p;
}

/*
 * Create the Lua state with the budget allocator when LuaJIT allows it, and
 * with the built-in allocator otherwise (the limit is then enforced by
 * 'my_hook').
 */
lua_State *LuaWrapper::new_state(MemoryBudget &budget) {
  if (custom_allocator_supported())
    return lua_newstate(budget_alloc, &budget);
  return luaL_newstate();
}

LuaWrapper::LuaWrapper(size_t memory_limit)
    : budget{0, memory_limit}, L(new_state(budget)) {
  if (!L)
    throw runtime_error("out of memory");

  // Same as what 'luaL_newstate()' does
  lua_atpanic(L, [](lua_State *LL) -> int {
    const char *msg = lua_tostring(LL, -1);
    fprintf(stderr, "PANIC: unprotected error in call to Lua API (%s)\n",
            msg ? msg : "?");
    return 0;
  });

  // Open the safe standard libraries in full ('os' and 'debug' are handled
  // below).
  //
  for (const luaL_Reg *lib = stdlibs; lib->func; ++lib) {
    lua_pushcfunction(L, lib->func);
    lua_pushstring(L, lib->name);
    lua_call(L, 1, 0);
  }

  // --- 'os': expose only clock/date/difftime/time ---
  //
  {
    lua_pushcfunction(L, luaopen_os);
    lua_pushstring(L, LUA_OSLIBNAME);
    lua_call(L, 1, 1); // [os_full] (also set global 'os' + package.loaded.os)

    copy_whitelisted(L, -1, os_whitelist); // [os_full][os_safe]

    lua_pushvalue(L, -1);
    lua_setglobal(L, LUA_OSLIBNAME); // global os = os_safe ; [os_full][os_safe]

    set_package_loaded(L, LUA_OSLIBNAME); // package.loaded.os = os_safe (pops)
    lua_pop(L, 1);                         // drop os_full
  }

  // --- 'debug': expose only getinfo; capture traceback for internal use ---
  //
  {
    lua_pushcfunction(L, luaopen_debug);
    lua_pushstring(L, LUA_DBLIBNAME);
    lua_call(L, 1, 1); // [debug_full]

    // Capture the original 'debug.traceback' as an upvalue of 'my_traceback'.
    // 'my_traceback' stays at stack slot [1] for the whole lifespan and is
    // used as the error handler in 'run()'; it is never exposed to scripts.
    //
    lua_getfield(L, -1, "traceback");     // [debug_full][traceback]
    lua_pushcclosure(L, my_traceback, 1); // [debug_full][my_traceback]

    copy_whitelisted(L, -2,
                     debug_whitelist); // [debug_full][my_traceback][debug_safe]

    lua_pushvalue(L, -1);
    lua_setglobal(L, LUA_DBLIBNAME); // global debug = debug_safe

    set_package_loaded(L, LUA_DBLIBNAME); // package.loaded.debug = safe (pops)

    lua_remove(L, -2); // drop debug_full ; [my_traceback]
  }

  L_ASSERT(lua_gettop(L) == 1); // only 'my_traceback' is there

  INVARIANT();
}

/*
 */
void LuaWrapper::destroy() {
  if (L) {
    lua_close(L);
    L = nullptr;
  }
}

/*
 * Lua hook, called every N instructions (see 'lua_sethook()').
 *
 * Debug hooks cannot have upvalues of their own (they're stored in Lua as
 * C pointers) so we need to pass the limits via registry:
 *
 *   registry[my_hook] = ms_uint   End limit for allowed execution (if any)
 *   registry[REGISTRY_KEY_MEMLIMIT] = kilobytes   Memory limit (if any)
 *
 * Also stops the script once the HTTP request has been cancelled. The C++
 * exception of the cancellation must not pass through the Lua frames, so it
 * is turned into a Lua error; 'Q3Server::query()' then reports the request
 * as cancelled.
 */
void LuaWrapper::my_hook(lua_State *L, lua_Debug *ar) {
  (void)ar; // debugging information not needed

  // Check the cancellation every 20th call, i.e. every 10000 instructions
  //
  static thread_local unsigned hook_calls = 0;
  if ((++hook_calls % 20) == 0) {
    bool cancelled = false;
    try {
      Fmi::check_cancelled(); // marks the request interrupted when it throws
    } catch (...) {
      cancelled = true;
    }
    if (cancelled) {
      luaL_error(L, "Request cancelled");
    }
  }

  L_GROW(1);

  lua_pushlightuserdata(L, REGISTRY_KEY_HOOK);
  lua_gettable(L, LUA_REGISTRYINDEX);

  auto run_until = (uint64_t)lua_tonumber(L, -1); // 0 if not set
  lua_pop(L, 1);

  if (run_until > 0 && now_ms() >= run_until) {
    // The script can catch the error with 'pcall()' and go on. From now on raise it at
    // every instruction, so that no Lua code gets to run and the script unwinds to the top.
    //
    lua_sethook(L, my_hook, LUA_MASKCOUNT, 1);
    luaL_error(L, "Script took too long to execute");
  }

  lua_pushlightuserdata(L, REGISTRY_KEY_MEMLIMIT);
  lua_gettable(L, LUA_REGISTRYINDEX);

  auto limit_kb = (uint64_t)lua_tonumber(L, -1); // 0 if not set
  lua_pop(L, 1);

  if (limit_kb > 0 && (uint64_t)lua_gc(L, LUA_GCCOUNT, 0) >= limit_kb) {
    luaL_error(L, "not enough memory");
  }
}

/*
 * [str|any]= func( [str|any] )
 *
 * If parameter is string, append complete stack trace to it.
 * Based on code from Lua 5.1.4 'lua.c'.
 *
 * Upvalue 1:    'debug.traceback' function
 */
int LuaWrapper::my_traceback(lua_State *L) {
  if (!lua_isstring(L, 1)) {
    return 1; // message not a string; keep it intact
  }

  L_GROW(3);

  lua_pushvalue(L, lua_upvalueindex(1));
  assert(lua_isfunction(L, -1));

  lua_pushvalue(L, 1); // duplicate of error message

  lua_pushinteger(L, 2); // depth; skip traceback and this function
  lua_call(L, 2 /*args*/,
           1 /*retval*/); // call upvalue (original 'debug.traceback')
  return 1;
}

/*
 * Run a query script, at 'L: [-1-args]'
 *
 * Returns 0 on success
 *       LUA_... error code + error message topmost on stack
 *       998 for trying to return multiple (binary) results (which cannot be
 * delivered by HTTP) 999 for internal bug situation
 */
int LuaWrapper::run(int args, RequestResponse &rr, double secs, int decimals
#ifdef CONFIG_BINARY_OUTPUT_ENABLED
                    ,
                    bool binary_q2
#endif
) {
  // Without a custom allocator the memory budget is checked by the hook
  //
  const bool hook_memlimit =
      (budget.limit > 0 && !custom_allocator_supported());

  if (hook_memlimit) {
    lua_pushlightuserdata(L, REGISTRY_KEY_MEMLIMIT); // the key
    lua_pushnumber(L, (double)(budget.limit / 1024));
    lua_settable(L, LUA_REGISTRYINDEX);
  }

  // Set up killtime hook if required. The hook also stops the script once the
  // request is cancelled, which is possible if the request has a token.
  //
  const bool hook_limits = (secs > 0.0 || hook_memlimit);
  const bool hook_cancel = static_cast<bool>(Fmi::current_cancellation_token());

  if (hook_limits || hook_cancel) {
    double run_until_ms =
        (secs > 0.0 ? ((double)now_ms()) + secs * 1000 : 0.0);

    // 'my_hook' is a C function pointer so we cannot give upvalues to it;
    // use Lua registry to pass the end time.
    //
    lua_pushlightuserdata(L, REGISTRY_KEY_HOOK); // the key
    lua_pushnumber(L, run_until_ms);
    lua_settable(L, LUA_REGISTRYINDEX);

    // Only LUA_MASKCOUNT will guarantee the hook gets called even in
    // mid of an eternal loop s.a. 'while(true) do end'.
    //
    // The count parameter affects the reaction time; it does not really
    // matter which value is here (as long as its >100 or so).
    //
    // NOTE: This is enough for finding accidental eternal loops but
    //      NOT ENOUGH TO COUNTERFIGHT MALICIOUS SCRIPTS intended to bring
    //      a server to its knees. Making a very elaborate 'string.gsub'
    //      call or similar will essentially take "forever" within a single
    //      Lua line. To counterattack such requires custom made protection
    //      to 'string.*' and 'table.*' (at least) features. Maybe Lua >5.1
    //      will provide more bullet proof sandboxing mechanisms for this.
    //      --AKa 27-Feb-2009
    //
    // NOTE: The script gets to run slightly longer than 'secs' since the check
    //      only happens every 'LUA_MASKCOUNT' commands. This should be okay.
    //
    // LuaJIT does not call hooks from JIT-compiled code, hence a compiled
    // loop would never be interrupted. Run limited scripts in the
    // interpreter; the heavy lifting is done in C++ anyway.
    //
    // A hook set only for the cancellation does not turn the JIT off, the
    // cancellation is then noticed only in interpreted code.
    //
    if (hook_limits) {
      luaJIT_setmode(L, 0, LUAJIT_MODE_ENGINE | LUAJIT_MODE_OFF);
    }

    lua_sethook(L, my_hook, LUA_MASKCOUNT, 500);
  }

  // Set output parameters
  //
  RegTools::set_Decimals(L, decimals);
#ifdef CONFIG_BINARY_OUTPUT_ENABLED
  RegTools::set_Binary(L, binary_q2);
#endif
  RegTools::set_JSONP(L, rr.get_jsonp_mode());

  // [1]: error function
  //  ...
  // [-1-args]: function to call (user provided code)
  // [...]: args

  L_GROW(2);
  lua_pushlightuserdata(L, (void *)&rr);
  lua_pushcclosure(L, run2_, 1 /*upvalues*/);

  lua_insert(L, -2 - args); // prior to the user code function

  // Catching C++ exceptions here is a safety precaution (should not happen)
  //
  // 'run2()' must be called with 'lua_pcall()' to catch any runtime errors
  // either in the user-provided code or in the conversion of return values.
  //
  try {
    int st = lua_pcall(L, args + 1, 0 /*retvals*/, 1 /*errfunc*/);
    return st;
  } catch (const E_ANY &e) {
    LOG_BUG("Uncaught exception: %s", e.what());
    L_GROW(1);
    lua_pushfstring(L, "Uncaught exception: %s", e.what());
    return 999;
  }
}

/*
 * 2nd stage of 'run', called via 'lua_pcall()' to collect all Lua errors with
 * just one 'lua_pcall()' (use of which is more costly than 'lua_call()' so
 * using just one is Good).
 *
 * void= run2( code_func [, ...] )
 *
 * Upvalues:
 *   1: 'rr' pointer
 */
int LuaWrapper::run2_(lua_State *L) {
  RequestResponse &rr =
      *((RequestResponse *)lua_touserdata(L, lua_upvalueindex(1)));

  lua_call(L, lua_gettop(L) - 1 /*args*/, LUA_MULTRET);

  // We can only provide one MIME type for the returned data. If all is text,
  // that's fine (and we can join multiple return values by newline). If there's
  // just one binary return value, that's also fine.
  //
  // For multiple (some binary) return values we could i.e. create a ZIP file on
  // the server side. Is this useful, or required? Could be used i.e. to craft
  // multiple pictures all at one round.
  //
  string mime = MIME_TEXT_UTF8;
  stringstream ss;

  unsigned retvals = lua_gettop(L);

#ifdef CONFIG_BINARY_OUTPUT_ENABLED
  if ((retvals > 1) && RegTools::get_Binary(L)) {
    luaL_error(L, "Cannot return multiple values as binary");
  }
#endif

  for (unsigned i = 1; i <= retvals; i++) {
    string_or_null mime2 = Q3Engine::result_(L, ss, i);

    // Text and JSON can be joined (by newline); binary (images, matrices)
    // cannot be combined with anything else.
    bool is_binary = mime2.c_str() && (mime2 != MIME_TEXT_UTF8) &&
                     (mime2 != MIME_JSON);

    if ((retvals > 1) && is_binary) {
      luaL_error(L, "Cannot return multiple values if one is non-text");
    }

    if (mime2.c_str()) {
      // NOLINTNEXTLINE(cppcoreguidelines-slicing): the null flag has been checked
      mime = mime2;
    }

    if (!is_binary) { // newline between multiple return values
      ss << "\n";
    }
  }

  rr.set_output(200, mime.c_str(), ss.str().c_str(), ss.str().size());

  return 0;
}
