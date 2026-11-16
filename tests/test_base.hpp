#include <iostream>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include "luacpp/luacpp.h"
#include "test_common.h"
using namespace luacpp;
using namespace std;

#undef NDEBUG
#include <assert.h>

#if defined(__SANITIZE_ADDRESS__)
#define LUACPP_TEST_HAS_ASAN 1
#elif defined(__clang__) && defined(__has_feature)
#if __has_feature(address_sanitizer)
#define LUACPP_TEST_HAS_ASAN 1
#endif
#endif

#ifndef LUACPP_TEST_HAS_ASAN
#define LUACPP_TEST_HAS_ASAN 0
#endif

static void TestLuaStateSetGet() {
    LuaState l(luaL_newstate(), true);
    const int value = 5;

    auto lobj = l.CreateInteger(value);
    assert(lobj.GetType() == LUA_TNUMBER);
    assert(lobj.ToNumber() == value);

    l.CreateInteger(321, "123");
    assert(l.GetInteger("123") == 321);

    auto p = (void*)0x12345678;
    auto lp = l.CreatePointer(p, "rp");
    assert(l.GetPointer("rp") == p);
    assert(lp.ToPointer() == p);

    auto t = l.CreateTable();
    l.Set("t1", t);
}

static void TestLuaStatePush() {
    LuaState l(luaL_newstate(), true);
    l.Push(l.CreateInteger(5));
    l.Push(l.CreateTable());
    l.Push(l.CreateFunction([]() -> void {}));
}

static void TestNil() {
    LuaState l(luaL_newstate(), true);

    auto lobj = l.Get("nilobj");
    assert(lobj.GetType() == LUA_TNIL);
}

static void TestString() {
    LuaState l(luaL_newstate(), true);

    const string var("ouonline");
    auto lobj = l.CreateString(var.c_str(), var.size(), "var");
    assert(lobj.GetType() == LUA_TSTRING);

    auto buf = lobj.ToStringRef();
    assert(string(buf.base, buf.size) == var);

    auto lobj2 = l.Get("var");
    auto buf2 = lobj2.ToStringRef();
    assert(string(buf2.base, buf2.size) == var);
}

static void TestTable() {
    LuaState l(luaL_newstate(), true);

    auto iterfunc = [](const LuaObject& key, const LuaObject& value) -> bool {
        cout << "    ";
        if (key.GetType() == LUA_TNUMBER) {
            cout << key.ToNumber();
        } else if (key.GetType() == LUA_TSTRING) {
            cout << key.ToString();
        } else {
            cout << "unsupported key type -> " << key.GetTypeName() << endl;
            return false;
        }

        if (value.GetType() == LUA_TNUMBER) {
            cout << " -> " << value.ToNumber() << endl;
        } else if (value.GetType() == LUA_TSTRING) {
            cout << " -> " << value.ToString() << endl;
        } else {
            cout << " -> unsupported iter value type: " << value.GetTypeName()
                 << endl;
        }

        return true;
    };

    cout << "table1:" << endl;
    l.DoString("var = {'mykey', value = 'myvalue', others = 'myothers'}");

    LuaTable table(l.Get("var"));
    table.ForEach(iterfunc);

    auto lobj = table.Get("others");
    assert(lobj.GetType() == LUA_TSTRING);
    auto buf = lobj.ToStringRef();
    assert(string(buf.base, buf.size) == "myothers");

    cout << "table2:" << endl;
    auto ltable = l.CreateTable();
    ltable.SetInteger("x", 5);
    ltable.SetString("o", "ouonline");
    ltable.Set("t", table);
    ltable.Set("func", l.CreateFunction(ReturnSelf<const char*>));
    ltable.ForEach(iterfunc);

    l.DoString("arr = {'a', 'c', 'e'}");
    LuaTable tbl(l.Get("arr"));
    assert(tbl.GetSize() == 3);
    tbl.ForEach([](uint32_t i, const LuaObject& value) -> bool {
        auto buf_ref = value.ToStringRef();
        const string s(buf_ref.base, buf_ref.size);
        cout << "[" << i << "] -> " << s << endl;
        if (i == 0) {
            assert(s == "a");
        } else if (i == 1) {
            assert(s == "c");
        } else if (i == 2) {
            assert(s == "e");
        }
        return true;
    });
    cout << "*****" << endl;
    tbl.ForEach([](uint32_t i, const LuaStringRef& value) -> bool {
        const string s(value.base, value.size);
        cout << "[" << i << "] -> " << s << endl;
        if (i == 0) {
            assert(s == "a");
        } else if (i == 1) {
            assert(s == "c");
        } else if (i == 2) {
            assert(s == "e");
        }
        return true;
    });
}

static void TestTableGetSet() {
    LuaState l(luaL_newstate(), true);
    auto ltable = l.CreateTable();

    ltable.SetInteger(123, 456);
    assert(ltable.GetInteger(123) == 456);

    ltable.SetInteger("123", 456);
    assert(ltable.GetInteger("123") == 456);

    auto p = (void*)0x3355378434;
    ltable.SetPointer("randomp", p);
    assert(ltable.GetPointer("randomp") == p);
    ltable.SetPointer(531, p);
    assert(ltable.GetPointer(531) == p);

    ltable.Set("func", l.CreateFunction(ReturnSelf<const char*>));
    auto return_self_func = LuaFunction(ltable.Get("func"));
    const string msg = "ouonline5";
    string ret_msg;
    auto ok = return_self_func.Execute(
        [&ret_msg](int, const LuaObject& lobj) -> bool {
            ret_msg = lobj.ToString();
            return true;
        },
        nullptr, msg.c_str());
    assert(ok);
    assert(ret_msg == msg);
}

static void TestFuncWithReturnValue() {
    LuaState l(luaL_newstate(), true);

    auto lfunc = l.CreateFunction(
        [](const char* msg) -> int {
            cout << "in std::function Echo(str): '" << msg << "'" << endl;
            return 5;
        },
        "Echo");

    const string msg = "calling cpp function with return value from cpp.";
    l.CreateString(msg.data(), msg.size(), "msg");

    lfunc.Execute(
        [](uint32_t, const LuaObject& lobj) -> bool {
            auto res = lobj.ToInteger();
            assert(res == 5);
            return true;
        },
        nullptr, l.Get("msg"));

    string errmsg;
    bool ok = l.DoString(
        "res = Echo('calling cpp function with return value from lua: ');"
        "io.write('return value -> ', res, '\\n')",
        &errmsg);
    assert(ok);
    assert(errmsg.empty());

    const string msg2 = "ouonline.net";
    l.DoString("function return2(a, b) return a, b end");
    LuaFunction(l.Get("return2"))
        .Execute(
            [&msg2](uint32_t i, const LuaObject& lobj) -> bool {
                if (i == 0) {
                    assert(lobj.ToInteger() == 5);
                    cout << "get [0] -> " << lobj.ToInteger() << endl;
                } else if (i == 1) {
                    auto buf = lobj.ToStringRef();
                    const string res2(buf.base, buf.size);
                    assert(res2 == msg2);
                    cout << "get [1] -> '" << res2 << "'" << endl;
                }
                return true;
            },
            nullptr, 5, msg2.c_str());
}

static void GlobalEcho(const char* msg) {
    cout << msg << endl;
}

static void TestFuncWithoutReturnValue() {
    LuaState l(luaL_newstate(), true);

    auto lfunc = l.CreateFunction(GlobalEcho, "Echo");
    lfunc.Execute(nullptr, nullptr,
                  "calling cpp function without return value from cpp");

    string errmsg;
    bool ok = l.DoString(
        "Echo('calling cpp function without return value from lua')", &errmsg);
    assert(ok);
    assert(errmsg.empty());
}

static void TestFuncWithBuiltinReferenceTypes() {
    LuaState l(luaL_newstate(), true);
    constexpr int value = 53142;
    auto lobj = l.CreateInteger(value, "var");
    auto lfunc = l.CreateFunction([&value](const LuaObject& lobj) -> void {
        cout << "value = " << lobj.ToInteger() << endl;
        assert(lobj.ToInteger() == value);
    });

    string errmsg;
    bool ok = lfunc.Execute(nullptr, &errmsg, lobj);
    assert(ok);
    assert(errmsg.empty());
}

static void TestFuncWithBuiltinPointerTypes() {
    LuaState l(luaL_newstate(), true);
    constexpr int value = 53142;
    auto lobj = l.CreateInteger(value, "var");
    auto lfunc = l.CreateFunction([&value](const LuaObject* lobj) -> void {
        cout << "value = " << lobj->ToInteger() << endl;
        assert(lobj->ToInteger() == value);
    });

    string errmsg;
    bool ok = lfunc.Execute(nullptr, &errmsg, &lobj);
    assert(ok);
    assert(errmsg.empty());
}

static void TestFuncWithPointerToBasicTypes() {
    LuaState l(luaL_newstate(), true);
    int v = 123;
    auto lfunc = l.CreateFunction([](int* v) -> void {
        *v = 456;
    });

    string errmsg;
    bool ok = lfunc.Execute(nullptr, &errmsg, &v);
    assert(ok);
    assert(errmsg.empty());
    assert(v == 456);
}

static int variadic_argument_func_demo(lua_State* l) {
    cout << "get argc = " << lua_gettop(l) << endl;
    return 0;
}

static void TestVariadicArguments() {
    LuaState l(luaL_newstate(), true);
    auto lfunc = l.CreateFunction(variadic_argument_func_demo, "VariadicFunc");

    string errmsg;
    bool ok = l.DoString("VariadicFunc(5)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString(
        "VariadicFunc(123, {'a', ['b'] = 2, ['c'] = 'd'}, 'ouonline')",
        &errmsg);
    assert(ok);
    assert(errmsg.empty());
}

static void TestUserdata1() {
    LuaState l(luaL_newstate(), true);

    auto lclass = l.CreateClass<ClassDemo>("ClassDemo")
                      .DefConstructor<const char*, int>()
                      .DefMember("get_object_addr",
                                 [](ClassDemo* obj) -> ClassDemo* {
                                     return obj;
                                 })
                      .DefMember("print", &ClassDemo::Print);

    auto lud = lclass.CreateInstance("ouonline", 5);
    auto ud = static_cast<ClassDemo*>(lud.ToPointer());
    ud->Set("in lua: Print test data from cpp");
    l.Set("tc", lud);
    l.DoString("tc:print()");

    l.DoString("obj = tc:get_object_addr();");
    auto obj_addr = static_cast<ClassDemo*>(l.Get("obj").ToPointer());

    assert(ud == obj_addr);
}

static void TestUserdata2() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefConstructor<const char*, int>()
        .DefMember("set", &ClassDemo::Set);
    l.DoString(
        "tc = ClassDemo('ouonline', 3); tc:set('in cpp: Print test data from "
        "lua')");
    static_cast<ClassDemo*>(l.Get("tc").ToPointer())->Print();
}

static void TestDoString() {
    LuaState l(luaL_newstate(), true);
    string errstr;
    bool ok = l.DoString("return 'ouonline', 5", &errstr,
                         [](uint32_t n, const LuaObject& lobj) -> bool {
                             cout << "output from resiter: ";
                             if (n == 0) {
                                 cout << lobj.ToString() << endl;
                             } else if (n == 1) {
                                 cout << lobj.ToNumber() << endl;
                             }
                             return true;
                         });
    assert(ok);
    assert(errstr.empty());
}

static void TestDoFile() {
    LuaState l(luaL_newstate(), true);
    string errstr;
    assert(!l.DoFile(__FILE__, &errstr));
    assert(!errstr.empty());
    cerr << "errmsg -> " << errstr << endl;
}

/* ---------------------- known-issue regression tests ---------------------- */

static void TestBoolConversion() {
    LuaState l(luaL_newstate(), true);
    bool value = false;

    l.CreateFunction([&value](bool v) -> void { value = v; },
                     "IssueTakeBool");
    l.CreateFunction([]() -> bool { return true; }, "IssueReturnBool");

    string errstr;
    assert(l.DoString("IssueTakeBool('non-empty string')", &errstr));
    assert(value);

    value = true;
    assert(l.DoString("IssueTakeBool(false)", &errstr));
    assert(!value);

    assert(l.DoString("res = IssueReturnBool(); tp = type(res)", &errstr));
    assert(l.Get("res").GetType() == LUA_TBOOLEAN);
    assert(l.Get("res").ToBool());
    const char* type_name = l.Get("tp").ToString();
    assert(type_name != nullptr && string(type_name) == "boolean");
}

static void TestNoCallbackResultLeak() {
    lua_State* L = luaL_newstate();
    {
        LuaState l(L, false);
        lua_settop(L, 0);

        string errstr;
        assert(l.DoString("return 1, 2", &errstr));
        // Invoke() returns before clearing pcall results when no callback
        // is supplied. DoString() then pops one result instead of the chunk,
        // leaving the chunk and the remaining values on the stack.
        assert(lua_gettop(L) == 0);
        lua_settop(L, 0);

        assert(l.DoString("return 1", &errstr));
        assert(lua_gettop(L) == 0);
        lua_settop(L, 0);

        assert(l.DoString("function issue_return_values() return 1, 2 end",
                          &errstr));
        assert(lua_gettop(L) == 0);
        lua_settop(L, 0);

        assert(l.GetFunction("issue_return_values").Execute());
        assert(lua_gettop(L) == 0);
        lua_settop(L, 0);

        const char* path = "luacpp_issue_return_values.lua";
        {
            ofstream file(path);
            file << "return 1, 2\n";
        }
        assert(l.DoFile(path, &errstr));
        assert(lua_gettop(L) == 0);
        lua_settop(L, 0);
        remove(path);
    }
    lua_close(L);
}

static void TestStringGetterLifetime() {
#if LUACPP_TEST_HAS_ASAN
    {
        LuaState l(luaL_newstate(), true);
        l.CreateInteger(123456789, "issue_number");

        const char* value = l.GetString("issue_number");
        assert(value != nullptr);
        l.DoString("collectgarbage('collect')");
        // the string was created by converting a number in a temporary
        // stack slot and then popped. Reading it after GC is a use-after-free.
        assert(strcmp(value, "123456789") == 0);
    }

    {
        LuaState l(luaL_newstate(), true);
        LuaObject obj = l.CreateInteger(987654321);
        const char* value = obj.ToString();
        assert(value != nullptr);
        l.DoString("collectgarbage('collect')");
        assert(strcmp(value, "987654321") == 0);
    }

    {
        LuaState l(luaL_newstate(), true);
        LuaTable table = l.CreateTable();
        table.SetInteger("issue_number", 55555);
        const char* value = table.GetString("issue_number");
        assert(value != nullptr);
        l.DoString("collectgarbage('collect')");
        assert(strcmp(value, "55555") == 0);
    }
#else
    cout << "[SKIP] TestStringGetterLifetime requires AddressSanitizer"
         << endl;
#endif
}

static void TestNonStringErrorObjects() {
    LuaState l(luaL_newstate(), true);
    string errstr;

    // errstr assignment dereferences a NULL returned by lua_tostring().
    assert(!l.DoString("error({})", &errstr));
    assert(!l.DoString("error(nil)", &errstr));
    assert(!l.DoString("error(false)", &errstr));
    assert(!l.DoString(
        "local mt = {__tostring=function() return 'boom' end};"
        "error(setmetatable({}, mt))",
        &errstr));

    assert(l.DoString("function issue_execute_error() error({}) end",
                      &errstr));
    assert(!l.GetFunction("issue_execute_error").Execute(nullptr, &errstr));
}

static void TestForEachStringRefKey() {
    LuaState l(luaL_newstate(), true);
    assert(l.DoString("t = {[1]='a', [2]='b', name='x'}"));

    LuaTable t(l.Get("t"));
    // constructing LuaStringRef from the lua_next() key converts a
    // numeric key in place; the next lua_next() call then panics.
    bool completed = t.ForEach(
        [](const LuaStringRef&, const LuaStringRef&) -> bool { return true; });
    assert(completed);
}

static void TestCxxExceptionAcrossLua() {
    LuaState l(luaL_newstate(), true);
    l.CreateFunction(
        [](int) -> void { throw runtime_error("boom"); }, "IssueThrow");

    string errstr;
    // the C++ exception is not caught at the export boundary.
    assert(!l.DoString("IssueThrow(1)", &errstr));
}

#if 0
// Issue 13: LuaRefObject has no ValueConverter conversion operator, so this
// must fail to compile until that issue is fixed. It cannot be added as a
// runtime test without a separate compile-fail target, and CMakeLists.txt is
// intentionally left untouched.
static void CompileCheckLuaRefObjectParameter() {
    LuaState l(luaL_newstate(), true);
    l.CreateFunction([](const LuaRefObject&) -> void {}, "issue13");
}
#endif
