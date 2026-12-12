/*
 * Copyright (C) 2026 RedHotBallBag
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <stdbool.h>
#include <stdint.h>

#define VKR_RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))
#define VKR_RGB(r, g, b) VKR_RGBA(r, g, b, 255)

enum vkr_font {
    VKR_DISPLAY,
    VKR_DISPLAY_SEMI,
    VKR_SANS,
    VKR_SANS_BOLD,
    VKR_MONO,
    VKR_MONO_BOLD,
    VKR_FONT_COUNT
};

struct vkr_ctx {
    VkInstance instance;
    VkPhysicalDevice phys;
    VkDevice dev;
    VkQueue queue;
    uint32_t family;
    PFN_vkGetDeviceProcAddr get_device_proc;
    VkPhysicalDeviceMemoryProperties mem;
    VkFormat color_format;
    uint32_t width, height;
    float scale;
    VkImageLayout final_layout;
    char const *font_path[VKR_FONT_COUNT];
    void (*log)(char const *fmt, ...);
};

struct vkr;

struct vkr *vkr_create(struct vkr_ctx const *ctx);

void vkr_begin_frame(struct vkr *r);
bool vkr_end_frame(struct vkr *r, VkCommandBuffer cmd, VkImage image, VkImageView view);
float vkr_scale(struct vkr const *r);
void vkr_set_gamma(struct vkr *r, float gamma);

void vkr_blend(struct vkr *r, bool additive);

void vkr_rect(struct vkr *r, float x, float y, float w, float h, uint32_t color);
void vkr_rect_grad(struct vkr *r, float x, float y, float w, float h, uint32_t top, uint32_t bottom);
void vkr_rect_gradh(struct vkr *r, float x, float y, float w, float h, uint32_t left, uint32_t right);
void vkr_tri(struct vkr *r, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t color);
void vkr_poly(struct vkr *r, float const *xy, int n, uint32_t color);
void vkr_rrect(struct vkr *r, float x, float y, float w, float h, float radius, uint32_t color);
void vkr_rrect_grad(struct vkr *r, float x, float y, float w, float h, float radius, uint32_t top, uint32_t bottom);
void vkr_shadow(struct vkr *r, float x, float y, float w, float h, float radius, float blur, uint32_t color);
void vkr_ring(struct vkr *r, float x, float y, float w, float h, float radius, float thickness, uint32_t color);
void vkr_circle(struct vkr *r, float cx, float cy, float radius, uint32_t color);
void vkr_circle_ring(struct vkr *r, float cx, float cy, float radius, float thickness, uint32_t color);
void vkr_line(struct vkr *r, float x0, float y0, float x1, float y1, float thickness, uint32_t color);
void vkr_glow(struct vkr *r, float cx, float cy, float radius, uint32_t color, float mid);
void vkr_vignette(struct vkr *r, float x, float y, float w, float h, float cx, float cy, float r0, float r1, uint32_t color, float alpha);
void vkr_scanlines(struct vkr *r, float x, float y, float w, float h, float period_px, uint32_t color, float strength);

int vkr_image_create(struct vkr *r, uint32_t w, uint32_t h, uint32_t const *rgba);
void vkr_image_destroy(struct vkr *r, int id);
void vkr_image_nearest(struct vkr *r, int id);
void vkr_image(struct vkr *r, int id, float x, float y, float w, float h, float radius, uint32_t color);
void vkr_image_uv(struct vkr *r, int id, float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t color);

void vkr_text(struct vkr *r, enum vkr_font font, float size, float x, float y, uint32_t color, char const *text);
float vkr_text_width(struct vkr *r, enum vkr_font font, float size, char const *text);

#define VKR_W 1920.0f
#define VKR_H 1080.0f
