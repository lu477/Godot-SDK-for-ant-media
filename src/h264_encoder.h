#ifndef H264_ENCODER_H
#define H264_ENCODER_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

namespace godot {

class H264Encoder : public RefCounted {
    GDCLASS(H264Encoder, RefCounted)

private:
    AVCodecContext* codec_ctx;
    AVFrame* frame;
    AVPacket* packet;
    SwsContext* sws_ctx;
    bool is_initialized;
    int64_t frame_count;
    bool last_was_keyframe;  // Added this line
    
    int width;
    int height;
    int fps;
    int bitrate;

protected:
    static void _bind_methods();

public:
    H264Encoder();
    ~H264Encoder();
    
    // Initialize the encoder
    bool initialize(int width, int height, int fps = 30, int bitrate_kbps = 2000);
    
    // Encode a YUV420 frame
    PackedByteArray encode_frame(const PackedByteArray& yuv_data);
    
    // Check if last frame was a keyframe
    bool last_frame_was_keyframe() const;
    
    // Cleanup
    void shutdown();
    
    bool is_encoder_initialized() const { return is_initialized; }
};

}

#endif // H264_ENCODER_H