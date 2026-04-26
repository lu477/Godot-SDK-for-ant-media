#ifndef VIEWPORT_CAPTURER_H
#define VIEWPORT_CAPTURER_H

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

namespace godot {

    class ViewportCapturer : public Node {
        GDCLASS(ViewportCapturer, Node)

    private:
        Viewport* target_viewport;
        bool is_capturing;
        int target_fps;
        double frame_time;
        double accumulator;

        // Frame dimensions
        int frame_width;
        int frame_height;

        // YUV420 buffer
        PackedByteArray yuv_buffer;

        void convert_rgb_to_yuv420(const PackedByteArray& rgb_data, int width, int height);

    protected:
        static void _bind_methods();

    public:
        ViewportCapturer();
        ~ViewportCapturer();

        void _process(double delta) override;

        // API methods
        void set_target_viewport(Viewport* viewport);
        Viewport* get_target_viewport() const;

        void start_capture(int fps = 30);
        void stop_capture();
        bool is_capturing_active() const;

        // Get the latest YUV420 frame
        PackedByteArray get_yuv_frame() const;
        int get_frame_width() const { return frame_width; }
        int get_frame_height() const { return frame_height; }
    };

}

#endif // VIEWPORT_
