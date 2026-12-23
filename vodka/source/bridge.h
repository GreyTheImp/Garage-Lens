#pragma once
#include <cstddef>
#include "vise.h"

struct ViseUiDrawBridge {
    uint32_t size = sizeof(ViseUiDrawBridge);
    void* ctx = nullptr;

    int (VISE_CALL* begin_window)(void* ctx, const char* title,
                                  float x, float y, float w, float h,
                                  uint32_t flags) = nullptr;
    void (VISE_CALL* end_window)(void* ctx) = nullptr;
    void (VISE_CALL* text)(void* ctx, const char* text) = nullptr;
    int (VISE_CALL* button)(void* ctx, const char* label) = nullptr;
    int (VISE_CALL* checkbox)(void* ctx, const char* label, int* in_out_checked) = nullptr;
    int (VISE_CALL* slider_float)(void* ctx, const char* label,
                                  float* in_out_val, float min_v, float max_v) = nullptr;
    int (VISE_CALL* slider_int)(void* ctx, const char* label,
                                int* in_out_val, int min_v, int max_v) = nullptr;
    void (VISE_CALL* separator)(void* ctx) = nullptr;
    void (VISE_CALL* same_line)(void* ctx) = nullptr;
    void (VISE_CALL* push_style_color)(void* ctx, uint32_t target,
                                       float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* pop_style_color)(void* ctx, int count) = nullptr;
    void (VISE_CALL* draw_rect)(void* ctx, float x, float y, float w, float h,
                                float r, float g, float b, float a, float rounding) = nullptr;
    void (VISE_CALL* draw_text)(void* ctx, float x, float y, const char* text,
                                float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* draw_line)(void* ctx, float x1, float y1, float x2, float y2,
                                float r, float g, float b, float a, float thickness) = nullptr;
    int (VISE_CALL* draw_image)(void* ctx, const char* path,
                                float x, float y, float w, float h,
                                float r, float g, float b, float a) = nullptr;
    uint32_t (VISE_CALL* load_font)(void* ctx, const char* path, float size_px) = nullptr;
    int (VISE_CALL* push_font)(void* ctx, uint32_t font_id) = nullptr;
    void (VISE_CALL* pop_font)(void* ctx) = nullptr;
    void (VISE_CALL* measure_text)(void* ctx, const char* text, uint32_t font_id,
                                   float* out_w, float* out_h) = nullptr;
    void (VISE_CALL* draw_text_ex)(void* ctx, float x, float y, const char* text,
                                   float r, float g, float b, float a,
                                   uint32_t font_id) = nullptr;

    // Appended for live streaming RGBA8 canvases and clipped phone/HUD layout.
    // Callers with older bridges must check size >= offsetof(field) + sizeof(field).
    uint32_t (VISE_CALL* create_canvas)(void* ctx, uint32_t width, uint32_t height) = nullptr;
    int (VISE_CALL* update_canvas)(void* ctx, uint32_t canvas_id,
                                   const uint8_t* rgba, std::size_t byte_len,
                                   uint32_t stride_bytes) = nullptr;
    int (VISE_CALL* draw_canvas)(void* ctx, uint32_t canvas_id,
                                 float x, float y, float w, float h,
                                 float r, float g, float b, float a) = nullptr;
    void (VISE_CALL* destroy_canvas)(void* ctx, uint32_t canvas_id) = nullptr;
    void (VISE_CALL* get_viewport_size)(void* ctx, float* out_w, float* out_h) = nullptr;
    void (VISE_CALL* push_clip_rect)(void* ctx, float x, float y, float w, float h) = nullptr;
    void (VISE_CALL* pop_clip_rect)(void* ctx) = nullptr;
    void (VISE_CALL* draw_rect_outline)(void* ctx, float x, float y, float w, float h,
                                        float r, float g, float b, float a,
                                        float rounding, float thickness) = nullptr;
};

inline bool hasCanvas(const ViseUiDrawBridge& ui) noexcept {
    return ui.size >= offsetof(ViseUiDrawBridge, destroy_canvas) + sizeof(ui.destroy_canvas)
        && ui.create_canvas && ui.update_canvas && ui.draw_canvas && ui.destroy_canvas;
}

// ABI 1.10 appends these functions to the HUD callback. Never read the
// extension on older hosts, even when compiled with a newer draw declaration.
inline bool publicCanvas(const vise_draw_api_v1& draw, ViseUiDrawBridge& ui) noexcept {
    if (draw.size < offsetof(vise_draw_api_v1, destroy_canvas) + sizeof(draw.destroy_canvas)
        || !draw.create_canvas || !draw.update_canvas || !draw.draw_canvas || !draw.destroy_canvas)
        return false;
    ui.ctx = draw.ctx;
    ui.create_canvas = draw.create_canvas;
    ui.update_canvas = draw.update_canvas;
    ui.draw_canvas = draw.draw_canvas;
    ui.destroy_canvas = draw.destroy_canvas;
    return true;
}
