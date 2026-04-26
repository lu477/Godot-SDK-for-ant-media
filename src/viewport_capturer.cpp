#include "viewport_capturer.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

//Grabs frames from Godot viewport, converts RGB to YUV420


using namespace godot;

ViewportCapturer::ViewportCapturer() {
    target_viewport = nullptr;
    is_capturing = false;
    target_fps = 30;
    frame_time = 1.0 / 30.0;
    accumulator = 0.0;
    frame_width = 0;
    frame_height = 0;
}

ViewportCapturer::~ViewportCapturer() {
    stop_capture();
}

void ViewportCapturer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_target_viewport", "viewport"), &ViewportCapturer::set_target_viewport);
    ClassDB::bind_method(D_METHOD("get_target_viewport"), &ViewportCapturer::get_target_viewport);
    ClassDB::bind_method(D_METHOD("start_capture", "fps"), &ViewportCapturer::start_capture, DEFVAL(30));
    ClassDB::bind_method(D_METHOD("stop_capture"), &ViewportCapturer::stop_capture);
    ClassDB::bind_method(D_METHOD("is_capturing_active"), &ViewportCapturer::is_capturing_active);
    ClassDB::bind_method(D_METHOD("get_yuv_frame"), &ViewportCapturer::get_yuv_frame);
    ClassDB::bind_method(D_METHOD("get_frame_width"), &ViewportCapturer::get_frame_width);
    ClassDB::bind_method(D_METHOD("get_frame_height"), &ViewportCapturer::get_frame_height);
}

void ViewportCapturer::set_target_viewport(Viewport* viewport) {
    target_viewport = viewport;
}

Viewport* ViewportCapturer::get_target_viewport() const {
    return target_viewport;
}

void ViewportCapturer::start_capture(int fps) {
    if (!target_viewport) {
        UtilityFunctions::printerr("ViewportCapturer: No target viewport set!");
        return;
    }

    target_fps = fps;
    frame_time = 1.0 / static_cast<double>(fps);
    accumulator = 0.0;
    is_capturing = true;

    // Get viewport size
    Vector2i size = target_viewport->get_visible_rect().size;
    frame_width = size.x;
    frame_height = size.y;

    // Allocate YUV420 buffer (Y plane + U plane + V plane)
    // Y = width * height, U = V = (width/2) * (height/2)
    int yuv_size = frame_width * frame_height + 2 * ((frame_width / 2) * (frame_height / 2));
    yuv_buffer.resize(yuv_size);

    UtilityFunctions::print("ViewportCapturer: Started capturing at ", fps, " fps (", frame_width, "x", frame_height, ")");
}

void ViewportCapturer::stop_capture() {
    is_capturing = false;
    UtilityFunctions::print("ViewportCapturer: Stopped capturing");
}

bool ViewportCapturer::is_capturing_active() const {
    return is_capturing;
}

void ViewportCapturer::_process(double delta) {
    if (!is_capturing || !target_viewport) {
        return;
    }

    accumulator += delta;

    // Capture at target FPS
    if (accumulator >= frame_time) {
        accumulator -= frame_time;

        // Get viewport texture
        Ref<ViewportTexture> viewport_texture = target_viewport->get_texture();
        if (viewport_texture.is_null()) {
            return;
        }

        // Get image from texture
        Ref<Image> image = viewport_texture->get_image();
        if (image.is_null()) {
            return;
        }

        // Convert to RGB8 if not already
        if (image->get_format() != Image::FORMAT_RGB8) {
            image->convert(Image::FORMAT_RGB8);
        }

        // Get raw RGB data
        PackedByteArray rgb_data = image->get_data();

        // Convert to YUV420
        convert_rgb_to_yuv420(rgb_data, frame_width, frame_height);
    }
}

void ViewportCapturer::convert_rgb_to_yuv420(const PackedByteArray& rgb_data, int width, int height) {
    // RGB to YUV420 conversion
    // YUV420 format: Y plane (full resolution) + U plane (quarter resolution) + V plane (quarter resolution)

    const uint8_t* rgb = rgb_data.ptr();
    uint8_t* yuv = yuv_buffer.ptrw();

    int y_size = width * height;
    int uv_size = (width / 2) * (height / 2);

    uint8_t* y_plane = yuv;
    uint8_t* u_plane = yuv + y_size;
    uint8_t* v_plane = yuv + y_size + uv_size;

    // Convert RGB to Y plane (full resolution)
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            int rgb_idx = (i * width + j) * 3;
            uint8_t r = rgb[rgb_idx];
            uint8_t g = rgb[rgb_idx + 1];
            uint8_t b = rgb[rgb_idx + 2];

            // ITU-R BT.601 conversion
            int y = ((66 * r + 129 * g + 25 * b + 128) >> 8) + 16;
            y_plane[i * width + j] = static_cast<uint8_t>(y < 0 ? 0 : (y > 255 ? 255 : y));
        }
    }

    // Convert RGB to U and V planes (downsampled 2x2)
    for (int i = 0; i < height; i += 2) {
        for (int j = 0; j < width; j += 2) {
            // Sample 2x2 block
            int rgb_idx = (i * width + j) * 3;
            uint8_t r = rgb[rgb_idx];
            uint8_t g = rgb[rgb_idx + 1];
            uint8_t b = rgb[rgb_idx + 2];

            // ITU-R BT.601 conversion
            int u = ((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128;
            int v = ((112 * r - 94 * g - 18 * b + 128) >> 8) + 128;

            int uv_idx = (i / 2) * (width / 2) + (j / 2);
            u_plane[uv_idx] = static_cast<uint8_t>(u < 0 ? 0 : (u > 255 ? 255 : u));
            v_plane[uv_idx] = static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        }
    }
}

PackedByteArray ViewportCapturer::get_yuv_frame() const {
    return yuv_buffer;
}
