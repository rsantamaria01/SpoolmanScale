"""Keep source discovery and dependency scanning in PlatformIO's normal pipeline."""
Import("env")
env.Append(CPPDEFINES=["BRADY_BENCH_TRACE"])
env.Replace(SRC_FILTER=["-<*>", "+<src/services/ble_service.cpp>", "+<src/services/brady.cpp>",
                        "+<fork/brady-test/main.cpp>", "+<fork/brady-test/adapters.cpp>",
                        "+<fork/brady-test/qr.c>"])
env.Replace(PROJECT_SRC_DIR=env.subst("$PROJECT_DIR"))
env.Append(CPPPATH=[env.subst("$PROJECT_DIR/src"),
                   env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV/lvgl/src/extra/libs/qrcode")])
