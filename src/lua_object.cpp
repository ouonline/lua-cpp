#include "luacpp/lua_object.h"

namespace luacpp {

bool LuaObject::ToBool() const {
    PushSelf();
    auto ret = lua_toboolean(m_l, -1);
    lua_pop(m_l, 1);
    return ret;
}

LuaStringRef LuaObject::ToStringRef() const {
    PushSelf();
    LuaStringRef ret = GetPinnedStringRef(m_l, -1);
    lua_pop(m_l, 1);

    return ret;
}

const char* LuaObject::ToString() const {
    PushSelf();
    const char* ret = GetPinnedString(m_l, -1);
    lua_pop(m_l, 1);
    return ret;
}

lua_Integer LuaObject::ToInteger() const {
    PushSelf();
    auto ret = lua_tointeger(m_l, -1);
    lua_pop(m_l, 1);
    return ret;
}

lua_Number LuaObject::ToNumber() const {
    PushSelf();
    auto ret = lua_tonumber(m_l, -1);
    lua_pop(m_l, 1);
    return ret;
}

void* LuaObject::ToPointer() const {
    PushSelf();
    auto ret = lua_touserdata(m_l, -1);
    lua_pop(m_l, 1);
    return ret;
}

}
