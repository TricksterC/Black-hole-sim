# Turns files into a C++ source of byte arrays, so the app ships as one binary
# and desktop and web read shaders the same way.
# Usage: cmake -DOUT=x.cpp "-DFILES=a|b" -P embed.cmake
string(REPLACE "|" ";" FILES "${FILES}")
set(body "#include \"embedded.h\"\n\nnamespace {\n")
set(table "")
foreach(path IN LISTS FILES)
  get_filename_component(name "${path}" NAME)
  string(MAKE_C_IDENTIFIER "${name}" id)
  file(READ "${path}" hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
  string(APPEND body "const unsigned char ${id}[] = {${bytes}0};\n")
  string(APPEND table "    if (name == \"${name}\") return {reinterpret_cast<const char*>(${id}), sizeof(${id}) - 1};\n")
endforeach()
file(WRITE "${OUT}" "${body}}  // namespace\n\nstd::string_view embeddedFile(std::string_view name) {\n${table}    return {};\n}\n")
