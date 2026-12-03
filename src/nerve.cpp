// ---------------------------------------------------------------------
// nerve.cpp (hydra)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#include "nerve.hpp"

#include <cstdint>
#include <iostream>

#include "host.hpp"
#include "system.hpp"
#include "vdc.hpp"

int nerve_t::l_line(lua_State *L)
{
    auto *sys = static_cast<system_t *>(lua_touserdata(L, lua_upvalueindex(1)));
    if (!sys) return 0;

    const int16_t x0 = static_cast<int16_t>(luaL_checkinteger(L, 1));
    const int16_t y0 = static_cast<int16_t>(luaL_checkinteger(L, 2));
    const int16_t x1 = static_cast<int16_t>(luaL_checkinteger(L, 3));
    const int16_t y1 = static_cast<int16_t>(luaL_checkinteger(L, 4));
    const uint8_t col = static_cast<uint8_t>(luaL_checkinteger(L, 5));

    sys->vdc->line(x0, y0, x1, y1, col);

    return 0;
}

int nerve_t::l_pset(lua_State *L)
{
    auto *sys = static_cast<system_t *>(lua_touserdata(L, lua_upvalueindex(1)));
    if (!sys) return 0;

    const int16_t x = static_cast<int16_t>(luaL_checkinteger(L, 1));
    const int16_t y = static_cast<int16_t>(luaL_checkinteger(L, 2));
    const uint8_t col = static_cast<uint8_t>(luaL_checkinteger(L, 3));

    sys->vdc->pset(x, y, col);

    return 0;
}

int nerve_t::l_set_bg_color(lua_State *L)
{
    auto *sys = static_cast<system_t *>(lua_touserdata(L, lua_upvalueindex(1)));
    if (!sys) return 0;

    const uint8_t r = static_cast<uint8_t>(luaL_checkinteger(L, 1));
    const uint8_t g = static_cast<uint8_t>(luaL_checkinteger(L, 2));
    const uint8_t b = static_cast<uint8_t>(luaL_checkinteger(L, 3));

    sys->r = r;
    sys->g = g;
    sys->b = b;

    return 0;
}

namespace {

void open_safe_libs(lua_State *L)
{
    static const luaL_Reg libs[] = {
        {"_G",            luaopen_base},
        {LUA_TABLIBNAME,  luaopen_table},
        {LUA_STRLIBNAME,  luaopen_string},
        {LUA_MATHLIBNAME, luaopen_math},
        {nullptr, nullptr}
    };
    for (const luaL_Reg *lib = libs; lib->func; ++lib) {
        luaL_requiref(L, lib->name, lib->func, 1);
        lua_pop(L, 1);
    }

    // The base library still exposes filesystem access
    for (const char *name : {"dofile", "loadfile"}) {
        lua_pushnil(L);
        lua_setglobal(L, name);
    }
}

}

nerve_t::nerve_t(system_t *owner)
    : L(nullptr)
    , sys(owner)
{
    L = luaL_newstate();
    if (!L) {
        std::cerr << "[nerve] Failed to create lua_State\n";
        return;
    }

    open_safe_libs(L);
    std::cout << "[nerve] Using " << LUA_RELEASE << "\n";

    lua_pushlightuserdata(L, sys);
    lua_pushcclosure(L, l_line, 1);
    lua_setglobal(L, "line");

    lua_pushlightuserdata(L, sys);
    lua_pushcclosure(L, l_pset, 1);
    lua_setglobal(L, "pset");

    lua_pushlightuserdata(L, sys);
    lua_pushcclosure(L, l_set_bg_color, 1);
    lua_setglobal(L, "set_bg_color");

    run_string(R"lua(
        print("Running " .. _VERSION .. " inside nerve inside hydra!")

        set_bg_color(0, 0, 0) -- Initial black

        function on_space_pressed()
          local r = math.random(0, 255)
          local g = math.random(0, 255)
          local b = math.random(0, 255)
          set_bg_color(r, g, b)
        end

        -- The name "TICK" is inspired by the standard callback functions
        -- of TIC-80
        function TICK()

          for i = 10, 20 do
            pset(i, i, 0xd8)
          end

          line(0, 179, 319, 0, 0x56)

        end
    )lua");
}

nerve_t::~nerve_t()
{
    if (L) {
        lua_close(L);
        L = nullptr;
    }
}

bool nerve_t::run_string(const char *code)
{
    if (!L || !code) {
        return false;
    }

    if (luaL_dostring(L, code) != LUA_OK) {
        std::cerr << "Lua error: " << lua_tostring(L, -1) << "\n";
        lua_pop(L, 1);
        return false;
    }

    return true;
}

void nerve_t::call(const char *func_name)
{
    if (!L || !func_name) {
        return;
    }

    lua_getglobal(L, func_name);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        std::cerr << "Lua callback error: " << lua_tostring(L, -1) << "\n";
        lua_pop(L, 1);
    }
}
