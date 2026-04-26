#include "h264_encoder.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

//Takes YUV frames, calls FFmpeg to encode them
//FFmpeg's libavcodec (specifically libx264)

using namespace godot;

H264Encoder::H264Encoder() {
    codec_ctx = nullptr;
    frame = nullptr;
    packet = nullptr;
    sws_ctx = nullptr;
    is_initialized = false;
    frame_count = 0;
    last_was_keyframe = false;
    width = 0;
    height = 0;
    fps = 30;
    bitrate = 2000;
}
H264Encoder::~H264Encoder() {
    shutdown();
}

void H264Encoder::_bind_methods() {
    ClassDB::bind_method(D_METHOD("initialize", "width", "height", "fps", "bitrate_kbps"), 
                        &H264Encoder::initialize, DEFVAL(30), DEFVAL(2000));
    ClassDB::bind_method(D_METHOD("encode_frame", "yuv_data"), &H264Encoder::encode_frame);
    ClassDB::bind_method(D_METHOD("last_frame_was_keyframe"), &H264Encoder::last_frame_was_keyframe);
    ClassDB::bind_method(D_METHOD("shutdown"), &H264Encoder::shutdown);
    ClassDB::bind_method(D_METHOD("is_encoder_initialized"), &H264Encoder::is_encoder_initialized);
}

bool H264Encoder::initialize(int p_width, int p_height, int p_fps, int bitrate_kbps) {
    if (is_initialized) {
        UtilityFunctions::printerr("H264Encoder: Already initialized!");
        return false;
    }
    
    width = p_width;
    height = p_height;
    fps = p_fps;
    bitrate = bitrate_kbps;
    
    // Find H.264 encoder
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!codec) {
        UtilityFunctions::printerr("H264Encoder: H.264 encoder not found!");
        return false;
    }
    
    // Allocate codec context
    codec_ctx = avcodec_alloc_context3(codec);
    if (!codec_ctx) {
        UtilityFunctions::printerr("H264Encoder: Could not allocate codec context!");
        return false;
    }
    
    // Set codec parameters
    codec_ctx->width = width;
    codec_ctx->height = height;
    codec_ctx->time_base = AVRational{1, fps};
    codec_ctx->framerate = AVRational{fps, 1};
    codec_ctx->bit_rate = bitrate * 1000;
    codec_ctx->gop_size = fps * 2;
    codec_ctx->keyint_min = 1;
    codec_ctx->max_b_frames = 0;
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    
    // H.264 specific options for low latency streaming
    av_opt_set(codec_ctx->priv_data, "preset", "ultrafast", 0);
    av_opt_set(codec_ctx->priv_data, "tune", "zerolatency", 0);
    av_opt_set(codec_ctx->priv_data, "profile", "baseline", 0);
    
    // Open codec
    int ret = avcodec_open2(codec_ctx, codec, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        UtilityFunctions::printerr("H264Encoder: Could not open codec: ", errbuf);
        avcodec_free_context(&codec_ctx);
        return false;
    }
    
    // Allocate frame
    frame = av_frame_alloc();
    if (!frame) {
        UtilityFunctions::printerr("H264Encoder: Could not allocate frame!");
        avcodec_free_context(&codec_ctx);
        return false;
    }
    
    frame->format = codec_ctx->pix_fmt;
    frame->width = width;
    frame->height = height;
    
    ret = av_frame_get_buffer(frame, 0);
    if (ret < 0) {
        UtilityFunctions::printerr("H264Encoder: Could not allocate frame buffer!");
        av_frame_free(&frame);
        avcodec_free_context(&codec_ctx);
        return false;
    }
    
    // Allocate packet
    packet = av_packet_alloc();
    if (!packet) {
        UtilityFunctions::printerr("H264Encoder: Could not allocate packet!");
        av_frame_free(&frame);
        avcodec_free_context(&codec_ctx);
        return false;
    }
    
    is_initialized = true;
    frame_count = 0;
    
    UtilityFunctions::print("H264Encoder: Initialized (", width, "x", height, " @ ", fps, " fps, ", bitrate, " kbps)");
    return true;
}

PackedByteArray H264Encoder::encode_frame(const PackedByteArray& yuv_data) {
    PackedByteArray result;
    
    if (!is_initialized) {
        UtilityFunctions::printerr("H264Encoder: Not initialized!");
        return result;
    }
    
    // Expected YUV420 size
    int expected_size = width * height + 2 * ((width / 2) * (height / 2));
    if (yuv_data.size() != expected_size) {
        UtilityFunctions::printerr("H264Encoder: Invalid YUV data size! Expected ", expected_size, " got ", yuv_data.size());
        return result;
    }
    
    // Make frame writable
    int ret = av_frame_make_writable(frame);
    if (ret < 0) {
        UtilityFunctions::printerr("H264Encoder: Could not make frame writable!");
        return result;
    }
    
    // Copy YUV data to frame
    const uint8_t* yuv = yuv_data.ptr();
    int y_size = width * height;
    int uv_size = (width / 2) * (height / 2);
    
    // Copy Y plane
    for (int i = 0; i < height; i++) {
        memcpy(frame->data[0] + i * frame->linesize[0], 
               yuv + i * width, 
               width);
    }
    
    // Copy U plane
    for (int i = 0; i < height / 2; i++) {
        memcpy(frame->data[1] + i * frame->linesize[1],
               yuv + y_size + i * (width / 2),
               width / 2);
    }
    
    // Copy V plane
    for (int i = 0; i < height / 2; i++) {
        memcpy(frame->data[2] + i * frame->linesize[2],
               yuv + y_size + uv_size + i * (width / 2),
               width / 2);
    }
    
    frame->pts = frame_count;
    frame->pict_type = AV_PICTURE_TYPE_NONE;  // Let encoder decide
    
    // Send frame to encoder
    ret = avcodec_send_frame(codec_ctx, frame);
    if (ret < 0) {
        UtilityFunctions::printerr("H264Encoder: Error sending frame to encoder!");
        return result;
    }
    
    // Receive encoded packet
    ret = avcodec_receive_packet(codec_ctx, packet);
    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
        // No packet available yet, this is normal
        frame_count++;
        last_was_keyframe = false;
        return result;
    } else if (ret < 0) {
        UtilityFunctions::printerr("H264Encoder: Error receiving packet from encoder!");
        return result;
    }
    
    // Copy packet data to result
    result.resize(packet->size);
    memcpy(result.ptrw(), packet->data, packet->size);
    
    bool is_keyframe = (packet->flags & AV_PKT_FLAG_KEY) != 0;
    last_was_keyframe = is_keyframe;  // Track keyframe status
    
    UtilityFunctions::print("H264Encoder: Encoded frame ", frame_count, 
                           " (", packet->size, " bytes, ",
                           (is_keyframe ? "keyframe" : "delta"), ")");
    
    av_packet_unref(packet);
    frame_count++;
    
    return result;
}

bool H264Encoder::last_frame_was_keyframe() const {
    // This would need to track the last packet's flags
    // For now, return false
    return false;
}

void H264Encoder::shutdown() {
    if (is_initialized) {
        // Flush encoder
        avcodec_send_frame(codec_ctx, nullptr);
        while (avcodec_receive_packet(codec_ctx, packet) == 0) {
            av_packet_unref(packet);
        }
    }
    
    if (packet) {
        av_packet_free(&packet);
        packet = nullptr;
    }
    
    if (frame) {
        av_frame_free(&frame);
        frame = nullptr;
    }
    
    if (codec_ctx) {
        avcodec_free_context(&codec_ctx);
        codec_ctx = nullptr;
    }
    
    if (sws_ctx) {
        sws_freeContext(sws_ctx);
        sws_ctx = nullptr;
    }
    
    is_initialized = false;
    UtilityFunctions::print("H264Encoder: Shutdown complete");
}