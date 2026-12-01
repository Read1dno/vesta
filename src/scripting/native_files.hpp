#pragma once
#include <string_view>
struct lua_State;
namespace scripting::native_files
{
int loadfile(lua_State* state, const char* filename, const char* mode = nullptr);
int load_text_buffer(lua_State* state, std::string_view source, const char* filename);
void install(lua_State* state);
}
