// ---------------------------------------------------------------------
// proton.hpp (punch)
//
// Copyright © 2026 elmerucr. All rights reserved.
// ---------------------------------------------------------------------

#ifndef PROTON_HPP
#define PROTON_HPP

#include <lua.hpp>

class system_t;

class proton_t {
private:
    lua_State *L;
    system_t  *sys;

    static int l_line(lua_State *L);
    static int l_pset(lua_State *L);

public:
    explicit proton_t(system_t *owner);
    ~proton_t();

    proton_t(const proton_t &) = delete;
    proton_t &operator=(const proton_t &) = delete;

    bool run_string(const char *code);
    void call(const char *func_name);
};

#endif // PROTON_HPP
