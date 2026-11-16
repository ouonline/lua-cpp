#include "test_common.h"

#undef NDEBUG
#include <assert.h>

int ClassDemo::st_value = 42;

static void TestClass() {
    LuaState l(luaL_newstate(), true);

    auto lclass = l.CreateClass<ClassDemo>("ClassDemo")
                      .DefConstructor<const char*, int>()
                      .DefMember("set", &ClassDemo::Set)
                      .DefMember("print", &ClassDemo::Print);

    string errmsg;
    bool ok = l.DoString(
        "tc = ClassDemo('abc', 5);"
        "tc:set('test class 1');"
        "tc:print();",
        &errmsg);
    assert(ok);
    assert(errmsg.empty());
}

static void TestClassConstructor() {
    LuaState l(luaL_newstate(), true);

    auto lclass = l.CreateClass<ClassDemo>("ClassDemo");

    lclass.DefConstructor();
    bool ok = l.DoString("tc = ClassDemo()");
    assert(ok);

    lclass.DefConstructor<const char*, int>();
    ok = l.DoString("tc = ClassDemo('ouonline', 5)");
    assert(ok);
}

static void TestClassProperty() {
    LuaState l(luaL_newstate(), true);
    auto lclass = l.CreateClass<Point>("Point")
                      .DefConstructor()
                      .DefMember<int>(
                          "x",
                          [](const Point* p) -> int {
                              return p->x;
                          },
                          [](Point* p, int v) -> void {
                              p->x = v;
                          })
                      .DefMember<int>(
                          "y",
                          [](const Point* p) -> int {
                              return p->y;
                          },
                          [](Point* p, int v) -> void {
                              p->y = v;
                          });

    auto lp1 = lclass.CreateInstance();
    auto p1 = static_cast<Point*>(lp1.ToPointer());
    assert(p1->x == 10);
    assert(p1->y == 20);

    l.Set("p1", lp1);
    l.DoString(
        "p2 = Point();"
        "print('x = ', p1.x);"
        "p1.x = 12345; p1.y = 54321;");
    assert(p1->x == 12345);
    assert(p1->y == 54321);

    auto lp2 = l.Get("p2");
    auto p2 = static_cast<Point*>(lp2.ToPointer());
    assert(p2->x == 10);
    assert(p2->y == 20);

    cout << "in cpp, p1 is [" << p1->x << ", " << p1->y << "], p2 is [" << p2->x
         << ", " << p2->y << "]" << endl;
}

static void TestClassPropertyReadWrite() {
    LuaState l(luaL_newstate(), true);
    auto lclass =
        l.CreateClass<Point>("Point")
            .DefConstructor()
            // read only
            .DefMember<int>(
                "x",
                [](const Point* p) -> int {
                    return p->x;
                },
                nullptr)
            // write only
            .DefMember<int>("y", nullptr, [](Point* p, int v) -> void {
                p->y = v;
            });

    auto lp1 = lclass.CreateInstance();
    auto p1 = static_cast<Point*>(lp1.ToPointer());
    assert(p1->x == 10);
    assert(p1->y == 20);

    l.Set("p1", lp1);
    string errmsg;
    bool ok = l.DoString(
        "print('x = ', p1.x);"
        "p1.y = 54321; p1.x = 12345;",
        &errmsg);
    assert(!ok);
    assert(!errmsg.empty());
    cerr << "errmsg -> '" << errmsg << "'" << endl;
    assert(p1->x == 10);
    assert(p1->y == 54321);

    cout << "in cpp, p1 is [" << p1->x << ", " << p1->y << "]" << endl;
}

static inline void GenericPrint(const char* msg) {
    cout << "C-style static member function: '" << msg << "'" << endl;
}

static inline void CMemberPrint(ClassDemo*, const char* msg) {
    cout << "C-style member function: '" << msg << "'" << endl;
}

static void TestClassMemberFunction() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefConstructor()
        .DefMember("set", &ClassDemo::Set)
        .DefMember("print", &ClassDemo::Print)
        .DefMember<const char* (ClassDemo::*)(const char*) const>(
            "echo_str", &ClassDemo::Echo) // overloaded function
        .DefMember<int (ClassDemo::*)(int) const>("echo_int", &ClassDemo::Echo)
        .DefMember("echo_m", &CMemberPrint)
        .DefMember("echo_s", [](ClassDemo*, const char* msg) -> void {
            cout << "lambda print(str): " << msg << endl;
        });

    const string expected_str = "test string in cpp 23333";
    const string chunk =
        "tc = ClassDemo();"
        "tc:set('content from lua'); tc:print();"
        "var1 = tc:echo_str('" +
        expected_str +
        "');"
        "var2 = tc:echo_int(55555);"
        "tc:echo_m('called by instance');"
        "tc:echo_s('called by instance')";

    bool ok = l.DoString(chunk.c_str());
    assert(ok);

    auto buf = l.Get("var1").ToStringRef();
    assert(string(buf.base, buf.size) == expected_str);

    auto var2 = l.Get("var2").ToInteger();
    assert(var2 == 55555);

    string errmsg;
    ok = l.DoString("ClassDemo:lambda_print('error!')", &errmsg);
    assert(!ok);
    assert(!errmsg.empty());
    cerr << "error: " << errmsg << endl;
}

static void TestClassStaticProperty() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefStatic<int>(
            "st_value",
            []() -> int {
                return ClassDemo::st_value;
            },
            [](int v) -> void {
                ClassDemo::st_value = v;
            });

    bool ok = l.DoString("vvv = ClassDemo.st_value");
    assert(ok);
    auto vvv = l.Get("vvv").ToInteger();
    assert(vvv == ClassDemo::st_value);
    cout << "get st_value = " << vvv << endl;

    ok = l.DoString("ClassDemo.st_value = 1023");
    assert(ok);
    assert(ClassDemo::st_value == 1023);
    cout << "after modification, get st_value = " << ClassDemo::st_value
         << endl;
}

static void TestClassStaticPropertyReadWrite() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefStatic<int>("st_value", nullptr, [](int v) -> void {
            ClassDemo::st_value = v;
        });

    string errmsg;
    bool ok = l.DoString("vvv = ClassDemo.st_value", &errmsg);
    assert(!ok);
    assert(!errmsg.empty());
    cout << "errmsg -> '" << errmsg << "'" << endl;
}

static void TestClassStaticMemberFunction() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefConstructor<const char*, int>()
        .DefStatic("s_echo", &ClassDemo::StaticEcho)
        .DefStatic("s_print", GenericPrint)
        .DefStatic("lambda_print", [](const char* msg) -> void {
            cout << "lambda print(str): '" << msg << "'" << endl;
        });

    bool ok = l.DoString(
        "ClassDemo:s_echo('called by class');"
        "tc = ClassDemo('ouonline', 5);"
        "tc:s_echo('called by instance');"
        "ClassDemo:s_print('called by class');"
        "tc:s_print('called by instance');"
        "ClassDemo:lambda_print('called by class');"
        "tc:lambda_print('called by instance');");
    assert(ok);
}

static int PrintAllStr(lua_State* l) {
    int argc = lua_gettop(l);
    for (int i = 2; i <= argc; ++i) {
        const char* s = lua_tostring(l, i);
        cout << "arg[" << i - 2 << "] -> " << s << endl;
    }
    return 0;
}

static void TestClassLuaMemberFunction() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefConstructor<const char*, int>()
        .DefMember("print_all_str", &PrintAllStr);

    bool ok = l.DoString(
        "t = ClassDemo('a', 1); t:print_all_str('3', '5', 'ouonline', '1', "
        "'2')");
    assert(ok);
}

static void TestClassLuaStaticMemberFunction() {
    LuaState l(luaL_newstate(), true);

    l.CreateClass<ClassDemo>("ClassDemo")
        .DefConstructor<const char*, int>()
        .DefStatic("print_all_str", &PrintAllStr);

    bool ok = l.DoString(
        "t = ClassDemo('b', 8);"
        "print('********************');"
        "t:print_all_str('1', 'ouonline', '3');"
        "print('********************');"
        "ClassDemo:print_all_str('2', '5', 'ouonline', '6');"
        "print('********************');");
    assert(ok);
}

static void TestClassStaticMemberInheritance() {
    LuaState l(luaL_newstate(), true);

    auto base = l.CreateClass<ClassDemo>("ClassDemo")
                    .DefConstructor()
                    .DefStatic("StaticEcho", &ClassDemo::StaticEcho)
                    .DefStatic<int>(
                        "st_value",
                        []() -> int {
                            return ClassDemo::st_value;
                        },
                        [](int v) -> void {
                            ClassDemo::st_value = v;
                        });

    l.CreateClass<DerivedDemo1>("DerivedDemo1")
        .AddBaseClass(base)
        .DefConstructor();

    string errmsg;
    bool ok = l.DoString("d1 = DerivedDemo1(); print(d1)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString("DerivedDemo1:StaticEcho('derived class')", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString("DerivedDemo1.st_value = 35142", &errmsg);
    assert(ok);
    assert(errmsg.empty());
    assert(DerivedDemo1::st_value == 35142);

    ok = l.DoString("d1.st_value = 76532", &errmsg);
    assert(ok);
    assert(errmsg.empty());
    assert(DerivedDemo1::st_value == 76532);
}

static void TestClassMemberInheritance() {
    LuaState l(luaL_newstate(), true);

    auto base = l.CreateClass<ClassDemo>("ClassDemo")
                    .DefConstructor()
                    .DefMember<const char* (ClassDemo::*)(const char*) const>(
                        "echo", &ClassDemo::Echo)
                    .DefStatic("StaticEcho", &ClassDemo::StaticEcho)
                    .DefMember<int>(
                        "m_value",
                        [](const ClassDemo* c) -> int {
                            return c->m_value;
                        },
                        [](ClassDemo* c, int v) -> void {
                            c->m_value = v;
                        });

    l.CreateClass<DerivedDemo1>("DerivedDemo1")
        .AddBaseClass(base)
        .DefConstructor();

    string errmsg;
    bool ok = l.DoString("d1 = DerivedDemo1(); print(d1)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString("print('d1.m_value = ', d1.m_value)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString(
        "d1.m_value = 35142; print('after update, m_value = ', d1.m_value)",
        &errmsg);
    assert(ok);
    assert(errmsg.empty());

    auto lud = l.Get("d1");
    assert(static_cast<DerivedDemo1*>(lud.ToPointer())->m_value == 35142);

    ok = l.DoString("d1:StaticEcho('derived instance')", &errmsg);
    assert(ok);
    assert(errmsg.empty());
}

static void TestClassMemberInheritance3() {
    LuaState l(luaL_newstate(), true);

    auto base = l.CreateClass<ClassDemo>("ClassDemo")
                    .DefConstructor()
                    .DefStatic("StaticEcho", &ClassDemo::StaticEcho)
                    .DefMember<const char* (ClassDemo::*)(const char*) const>(
                        "echo", &ClassDemo::Echo)
                    .DefMember<int>(
                        "m_value",
                        [](const ClassDemo* c) -> int {
                            return c->m_value;
                        },
                        [](ClassDemo* c, int v) -> void {
                            c->m_value = v;
                        });

    auto derived1 = l.CreateClass<DerivedDemo1>("DerivedDemo1")
                        .AddBaseClass(base)
                        .DefConstructor();

    auto derived2 = l.CreateClass<DerivedDemo2>("DerivedDemo2")
                        .AddBaseClass(derived1)
                        .DefConstructor();

    string errmsg;
    bool ok = l.DoString("d2 = DerivedDemo2(); print(d2)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString("print('d2.m_value = ', d2.m_value)", &errmsg);
    assert(ok);
    assert(errmsg.empty());

    ok = l.DoString(
        "d2.m_value = 35142; print('after update, m_value = ', d2.m_value)",
        &errmsg);
    assert(ok);
    assert(errmsg.empty());

    auto lud = l.Get("d2");
    assert(static_cast<DerivedDemo1*>(lud.ToPointer())->m_value == 35142);
    assert(static_cast<DerivedDemo2*>(lud.ToPointer())->m_value == 35142);

    ok = l.DoString("d2:StaticEcho('derived instance2')", &errmsg);
    assert(ok);
    assert(errmsg.empty());
}

/* ---------------------- known-issue regression tests ---------------------- */

struct IssueCtorProbe {
    int value;
    IssueCtorProbe() : value(0) {}
    explicit IssueCtorProbe(int v) : value(v) {}
    IssueCtorProbe(int a, int b) : value(a + b) {}
};

struct IssueBasicProbe {
    int value;
    IssueBasicProbe() : value(1) {}
};

struct IssueMiB1 {
    int a;
    IssueMiB1() : a(111) {}
};

struct IssueMiB2 {
    int b;
    IssueMiB2() : b(222) {}
};

struct IssueMiD : IssueMiB1, IssueMiB2 {
    IssueMiD() : IssueMiB1(), IssueMiB2() {}
};

struct IssueMiB1Empty {};

struct IssueMiB2Static {};

struct IssueMiDStatic : IssueMiB1Empty, IssueMiB2Static {};

struct IssueTypeA {
    int a;
    IssueTypeA() : a(111) {}
    int Get() const { return a; }
};

struct IssueTypeB {
    int b;
    IssueTypeB() : b(222) {}
};

static int g_issue_mi_static_value = 7;
static int g_issue_static_value = 5;
static int g_issue_static_getter_calls = 0;

static const char* IssueDotEcho(const char* msg) {
    return msg;
}

static void TestConstructorArgumentCount() {
    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueCtorExtraOne").DefConstructor<int>();
        string errstr;
        assert(l.DoString("obj = IssueCtorExtraOne(5, 99)", &errstr));
        // luacpp_constructor() calls lua_pop(l, argc) and assumes the
        // caller supplied exactly argc arguments. With an extra argument the
        // new instance is not the top of the stack, so the constructor
        // returns the extra argument instead.
        assert(l.Get("obj").GetType() == LUA_TUSERDATA);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueCtorExtraZero")
            .DefConstructor();
        string errstr;
        assert(l.DoString("obj = IssueCtorExtraZero(7)", &errstr));
        assert(l.Get("obj").GetType() == LUA_TUSERDATA);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueCtorOneOfTwo")
            .DefConstructor<int, int>();
        string errstr;
        assert(l.DoString("obj = IssueCtorOneOfTwo(1)", &errstr));
        assert(l.Get("obj").GetType() == LUA_TUSERDATA);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueCtorMissing")
            .DefConstructor<int, int>();
        string errstr;
        // with fewer arguments than argc this underflows the Lua stack.
        l.DoString("obj = IssueCtorMissing()", &errstr);
    }
}

static void TestNonStringKeys() {
    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueBasicProbe>("IssueNonStringClass").DefConstructor();
        string errstr;
        // lua_tostring() returns NULL for a table key, which is then
        // passed to lua_getfield().
        l.DoString("x = IssueNonStringClass[{}]", &errstr);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueBasicProbe>("IssueNonStringInstance")
            .DefConstructor();
        string errstr;
        l.DoString("p = IssueNonStringInstance(); x = p[{}]", &errstr);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueBasicProbe>("IssueNonStringClassNewIndex")
            .DefConstructor();
        string errstr;
        l.DoString("IssueNonStringClassNewIndex[{}] = 1", &errstr);
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueBasicProbe>("IssueNonStringInstNewIndex")
            .DefConstructor();
        string errstr;
        l.DoString("p = IssueNonStringInstNewIndex(); p[{}] = 1", &errstr);
    }
}

static void TestPropertyCallbackErrors() {
    {
        lua_State* L = luaL_newstate();
        LuaState l(L, true);
        l.CreateClass<IssueBasicProbe>("IssueBadStatic")
            .DefStatic<int>(
                "get", [L]() -> int {
                    luaL_error(L, "static getter error");
                    return 0;
                },
                nullptr)
            .DefStatic<int>("set", nullptr, [L](int) -> void {
                luaL_error(L, "static setter error");
            });

        string errstr;
        // the lua_pcall() status of property getters/setters is ignored.
        assert(!l.DoString("x = IssueBadStatic.get", &errstr));
        assert(!l.DoString("IssueBadStatic.set = 1", &errstr));
    }

    {
        lua_State* L = luaL_newstate();
        LuaState l(L, true);
        l.CreateClass<IssueBasicProbe>("IssueBadMember")
            .DefConstructor()
            .DefMember<int>(
                "get", [L](const IssueBasicProbe*) -> int {
                    luaL_error(L, "member getter error");
                    return 0;
                },
                nullptr)
            .DefMember<int>(
                "set", nullptr,
                [L](IssueBasicProbe*, int) -> void {
                    luaL_error(L, "member setter error");
                });

        string errstr;
        assert(!l.DoString("p = IssueBadMember(); x = p.get", &errstr));
        assert(!l.DoString("p.set = 1", &errstr));
    }

    {
        LuaState l(luaL_newstate(), true);
        auto base = l.CreateClass<IssueBasicProbe>("IssueBadBase")
                        .DefConstructor()
                        .DefMember<int>(
                            "ro",
                            [](const IssueBasicProbe* p) -> int {
                                return p->value;
                            },
                            nullptr)
                        .DefMember<int>("wo", nullptr,
                                        [](IssueBasicProbe*, int) -> void {});
        l.CreateClass<IssueBasicProbe>("IssueBadDerived")
            .AddBaseClass(base)
            .DefConstructor();

        string errstr;
        assert(!l.DoString("d = IssueBadDerived(); d.ro = 5", &errstr));
        assert(!l.DoString("x = d.wo", &errstr));
    }
}

static void TestStaticPropertyThroughInstance() {
    {
        LuaState l(luaL_newstate(), true);
        auto cls = l.CreateClass<IssueBasicProbe>("IssueStaticInst")
                       .DefConstructor()
                       .DefStatic<int>(
                           "s", []() -> int { return 42; },
                           [](int) -> void {});
        l.Set("p", cls.CreateInstance());

        string errstr;
        assert(l.DoString("res = p.s", &errstr));
        // instance __index returns the property descriptor table.
        assert(l.Get("res").GetType() == LUA_TNUMBER);
        assert(l.Get("res").ToInteger() == 42);
    }

    {
        LuaState l(luaL_newstate(), true);
        auto base = l.CreateClass<IssueBasicProbe>("IssueStaticBaseInst")
                        .DefConstructor()
                        .DefStatic<int>(
                            "s", []() -> int { return 43; },
                            [](int) -> void {});
        l.CreateClass<IssueBasicProbe>("IssueStaticDerivedInst")
            .AddBaseClass(base)
            .DefConstructor();

        string errstr;
        assert(l.DoString("d = IssueStaticDerivedInst(); res = d.s",
                          &errstr));
        assert(l.Get("res").GetType() == LUA_TNUMBER);
        assert(l.Get("res").ToInteger() == 43);
    }

    {
        LuaState l(luaL_newstate(), true);
        auto cls = l.CreateClass<IssueBasicProbe>("IssueStaticWOInst")
                       .DefConstructor()
                       .DefStatic<int>("wo", nullptr, [](int) -> void {});
        l.Set("p", cls.CreateInstance());

        string errstr;
        assert(!l.DoString("res = p.wo", &errstr));
    }
}

static void TestInheritedStaticPropertyWrite() {
    {
        LuaState l(luaL_newstate(), true);
        g_issue_static_value = 5;
        g_issue_static_getter_calls = 0;

        auto base = l.CreateClass<IssueBasicProbe>("IssueInheritStaticBase")
                        .DefConstructor()
                        .DefStatic<int>(
                            "s",
                            []() -> int {
                                ++g_issue_static_getter_calls;
                                return g_issue_static_value;
                            },
                            [](int v) -> void { g_issue_static_value = v; });
        l.CreateClass<IssueBasicProbe>("IssueInheritStaticDerived")
            .AddBaseClass(base)
            .DefConstructor();

        string errstr;
        assert(l.DoString("IssueInheritStaticDerived.s = 123", &errstr));
        assert(g_issue_static_value == 123);
        // the existence check uses __index, invoking the getter.
        assert(g_issue_static_getter_calls == 0);
    }

    {
        int written = 0;
        LuaState l(luaL_newstate(), true);
        auto base = l.CreateClass<IssueBasicProbe>("IssueInheritWOBase")
                        .DefConstructor()
                        .DefStatic<int>(
                            "wo", nullptr,
                            [&written](int v) -> void { written = v; });
        l.CreateClass<IssueBasicProbe>("IssueInheritWODerived")
            .AddBaseClass(base)
            .DefConstructor();

        string errstr;
        // the getter existence check makes a write-only property fail.
        assert(l.DoString("IssueInheritWODerived.wo = 42", &errstr));
        assert(written == 42);
    }

    {
        lua_State* L = luaL_newstate();
        bool setter_called = false;
        {
            LuaState l(L, true);
            auto base = l.CreateClass<IssueBasicProbe>("IssueInheritNilBase")
                            .DefConstructor()
                            .DefStatic<LuaObject>(
                                "s",
                                [L]() -> LuaObject { return LuaObject(L); },
                                [&setter_called](LuaObject) -> void {
                                    setter_called = true;
                                });
            l.CreateClass<IssueBasicProbe>("IssueInheritNilDerived")
                .AddBaseClass(base)
                .DefConstructor();

            string errstr;
            assert(l.DoString("IssueInheritNilDerived.s = 1", &errstr));
            // a getter returning nil is treated as "not found", so the
            // setter is skipped.
            assert(setter_called);
        }
    }
}

static void TestMultipleInheritance() {
    {
        LuaState l(luaL_newstate(), true);
        auto b1 = l.CreateClass<IssueMiB1>("IssueMiB1")
                      .DefConstructor()
                      .DefMember<int>(
                          "a", [](const IssueMiB1* p) -> int { return p->a; },
                          nullptr);
        auto b2 = l.CreateClass<IssueMiB2>("IssueMiB2")
                      .DefConstructor()
                      .DefMember<int>(
                          "b", [](const IssueMiB2* p) -> int { return p->b; },
                          nullptr);
        l.CreateClass<IssueMiD>("IssueMiD")
            .AddBaseClass(b1)
            .AddBaseClass(b2)
            .DefConstructor();

        string errstr;
        assert(l.DoString("d = IssueMiD(); res = d.b", &errstr));
        // the base subobject pointer offset is not adjusted.
        assert(l.Get("res").GetType() == LUA_TNUMBER);
        assert(l.Get("res").ToInteger() == 222);
    }

    {
        LuaState l(luaL_newstate(), true);
        g_issue_mi_static_value = 7;

        auto b1 = l.CreateClass<IssueMiB1Empty>("IssueMiB1Empty")
                      .DefConstructor();
        auto b2 = l.CreateClass<IssueMiB2Static>("IssueMiB2Static")
                      .DefConstructor()
                      .DefStatic<int>(
                          "sp", []() -> int {
                              return g_issue_mi_static_value;
                          },
                          [](int v) -> void { g_issue_mi_static_value = v; });
        l.CreateClass<IssueMiDStatic>("IssueMiDStatic")
            .AddBaseClass(b1)
            .AddBaseClass(b2)
            .DefConstructor();

        string errstr;
        assert(l.DoString("d = IssueMiDStatic(); d.sp = 123", &errstr));
        // __newindex returns after the first parent class.
        assert(g_issue_mi_static_value == 123);
    }
}

static void TestStaticFunctionDotCall() {
    LuaState l(luaL_newstate(), true);
    l.CreateClass<IssueBasicProbe>("IssueDotCall")
        .DefStatic("Echo", &IssueDotEcho);

    string errstr;
    assert(l.DoString(
        "colon = IssueDotCall:Echo('colon');"
        "dot = IssueDotCall.Echo('dot')",
        &errstr));

    const char* colon = l.Get("colon").ToString();
    assert(colon != nullptr && string(colon) == "colon");

    // static functions are registered with argoffset 1, so a dot call
    // skips the first real argument and passes nil instead.
    const char* dot = l.Get("dot").ToString();
    assert(dot != nullptr && string(dot) == "dot");
}

static void TestCreateClassDocumentedBehavior() {
    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueRepeatClass");
        LuaObject first = l.Get("IssueRepeatClass");
        l.CreateClass<IssueCtorProbe>("IssueRepeatClass");
        LuaObject second = l.Get("IssueRepeatClass");

        // README: "If name is already exported, that class is returned."
        assert(first.ToPointer() == second.ToPointer());
    }

    {
        LuaState l(luaL_newstate(), true);
        l.CreateClass<IssueCtorProbe>("IssueAutoDefaultCtor");
        string errstr;
        // README: CreateClass() adds a default constructor.
        assert(l.DoString("obj = IssueAutoDefaultCtor()", &errstr));
    }
}

static void TestMemberFunctionTypeConfusion() {
    LuaState l(luaL_newstate(), true);
    l.CreateClass<IssueTypeA>("IssueTypeA")
        .DefConstructor()
        .DefMember("get", &IssueTypeA::Get);
    l.CreateClass<IssueTypeB>("IssueTypeB").DefConstructor();

    string errstr;
    // member functions trust lua_touserdata(l, 1) without checking that
    // the userdata belongs to the expected class.
    assert(!l.DoString(
        "a = IssueTypeA(); b = IssueTypeB();"
        "local f = getmetatable(a).get;"
        "res = f(b)",
        &errstr));
}

#if 0
// Issue 12: DefMember() rejects an lvalue callable and therefore this does not
// compile until the issue is fixed. It cannot be a runtime test without a
// compile-fail target; CMakeLists.txt is intentionally left untouched.
static void CompileCheckDefMemberLvalue() {
    LuaState l(luaL_newstate(), true);
    auto fn = [](IssueBasicProbe*) -> void {};
    l.CreateClass<IssueBasicProbe>("IssueDefMemberLvalue")
        .DefConstructor()
        .DefMember("member", fn);
}
#endif

// Issues 15a/15b: header self-containment and include-order checks cannot be
// expressed in a translation unit that has already included luacpp.h. They
// require separate compile-fail translation units, which are not added here
// because CMakeLists.txt must not be modified.
