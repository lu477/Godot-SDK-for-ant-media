#ifndef RTMP_STREAMER_H
#define RTMP_STREAMER_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h> 
}

namespace godot {

class RTMPStreamer : public RefCounted {
    GDCLASS(RTMPStreamer, RefCounted)

private:
    AVFormatContext* format_ctx;
    AVStream* video_stream;
    AVCodecContext* codec_ctx;
    bool is_streaming;
    int64_t frame_count;
    int64_t start_time;
    
    int width;
    int height;
    int fps;

protected:
    static void _bind_methods();

public:
    RTMPStreamer();
    ~RTMPStreamer();
    
    // Initialize RTMP stream
    bool initialize(const String& rtmp_url, int width, int height, int fps = 30, int bitrate_kbps = 2000);
    
    // Send an encoded H.264 frame
    bool send_frame(const PackedByteArray& encoded_frame, bool is_keyframe);
    
    // Stop streaming
    void stop();
    
    bool is_active() const { return is_streaming; }
};

}

#endif // RTMP_STREAMER_H