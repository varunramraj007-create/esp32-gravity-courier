# Pure C game core (no ESP-IDF headers): logic, rendering, menus and the
# generated level/sprite data. Also built on the laptop by tests/ and host/.
file(GLOB CORE_SRCS "src/*.c" "assets/*.c")
idf_component_register(SRCS ${CORE_SRCS}
                       INCLUDE_DIRS "include")
