#pragma once

#include <imgui.h>

#include <string_view>

struct ID3D11DeviceContext;

namespace render::esp_text
{
void bind(ID3D11DeviceContext* context) noexcept;
void release() noexcept;

void enqueue(const ImDrawList* list, ImFont* font, float size, ImVec2 position, ImU32 color, std::string_view text,
             bool outlined);
void flush(ImDrawList* list);
}
