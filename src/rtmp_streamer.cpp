#include "rtmp_streamer.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

// Takes H.264 packets, calls FFmpeg to stream them
// Using FFmpeg's libavformat

RTMPStreamer::RTMPStreamer() {
    format_ctx = nullptr;
    video_stream = nullptr;
    codec_ctx = nullptr;
    is_streaming = false;
    frame_count = 0;
    start_time = 0;
    width = 0;
    height = 0;
    fps = 30;
}

RTMPStreamer::~RTMPStreamer() {
    stop();
}

void RTMPStreamer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("initialize", "rtmp_url", "width", "height", "fps", "bitrate_kbps"),
                         &RTMPStreamer::initialize, DEFVAL(30), DEFVAL(2000));
    ClassDB::bind_method(D_METHOD("send_frame", "encoded_frame", "is_keyframe"), &RTMPStreamer::send_frame);
    ClassDB::bind_method(D_METHOD("stop"), &RTMPStreamer::stop);
    ClassDB::bind_method(D_METHOD("is_active"), &RTMPStreamer::is_active);
}

bool RTMPStreamer::initialize(const String& rtmp_url, int p_width, int p_height, int p_fps, int bitrate_kbps) {
    if (is_streaming) {
        UtilityFunctions::printerr("RTMPStreamer: Already streaming!");
        return false;
    }

    width = p_width;
    height = p_height;
    fps = p_fps;

    // Allocate output format context
    const char* url = rtmp_url.utf8().get_data();
    int ret = avformat_alloc_output_context2(&format_ctx, nullptr, "flv", url);
    if (ret < 0) {
        UtilityFunctions::printerr("RTMPStreamer: Could not create output context");
        return false;
    }

    // Create video stream (no encoder - we're receiving pre-encoded frames)
    video_stream = avformat_new_stream(format_ctx, nullptr);
    if (!video_stream) {
        UtilityFunctions::printerr("RTMPStreamer: Could not create video stream");
        avformat_free_context(format_ctx);
        format_ctx = nullptr;
        return false;
    }

    // Set stream parameters for H.264
    video_stream->codecpar->codec_type = AVMEDIA_TYPE_VIDEO;
    video_stream->codecpar->codec_id = AV_CODEC_ID_H264;
    video_stream->codecpar->width = width;
    video_stream->codecpar->height = height;
    video_stream->codecpar->format = AV_PIX_FMT_YUV420P;
    video_stream->time_base = AVRational{1, fps};

    // Open output file/stream
    if (!(format_ctx->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&format_ctx->pb, url, AVIO_FLAG_WRITE);
        if (ret < 0) {
            char errbuf[AV_ERROR_MAX_STRING_SIZE];
            av_strerror(ret, errbuf, sizeof(errbuf));
            UtilityFunctions::printerr("RTMPStreamer: Could not open output URL: ", url, " - ", errbuf);
            avformat_free_context(format_ctx);
            format_ctx = nullptr;
            return false;
        }
    }

    // Write header
    ret = avformat_write_header(format_ctx, nullptr);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        UtilityFunctions::printerr("RTMPStreamer: Error writing header: ", errbuf);
        if (format_ctx->pb) avio_closep(&format_ctx->pb);
        avformat_free_context(format_ctx);
        format_ctx = nullptr;
        return false;
    }

    is_streaming = true;
    frame_count = 0;
    start_time = av_gettime_relative();

    UtilityFunctions::print("RTMPStreamer: Started streaming to ", rtmp_url, " (", width, "x", height, " @ ", fps, " fps)");
    return true;
}

bool RTMPStreamer::send_frame(const PackedByteArray& encoded_frame, bool is_keyframe) {
    if (!is_streaming || !format_ctx) {
        UtilityFunctions::printerr("RTMPStreamer: Not initialized!");
        return false;
    }
    
    if (encoded_frame.size() == 0) {
        return false;
    }
    
    // Create packet from pre-encoded data
    AVPacket* pkt = av_packet_alloc();
    if (!pkt) {
        UtilityFunctions::printerr("RTMPStreamer: Could not allocate packet!");
        return false;
    }
    
    // Allocate and copy data
    av_new_packet(pkt, encoded_frame.size());
    memcpy(pkt->data, encoded_frame.ptr(), encoded_frame.size());
    
    // Set packet properties
    pkt->stream_index = video_stream->index;
    pkt->pts = frame_count;
    pkt->dts = frame_count;
    pkt->duration = 1;
    
    if (is_keyframe) {
        pkt->flags |= AV_PKT_FLAG_KEY;
    }
    
    // Rescale timestamps to stream timebase
    av_packet_rescale_ts(pkt, AVRational{1, fps}, video_stream->time_base);
    
    // Write packet
    int ret = av_interleaved_write_frame(format_ctx, pkt);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        UtilityFunctions::printerr("RTMPStreamer: Error writing frame: ", errbuf);
        av_packet_free(&pkt);
        return false;
    }
    
    av_packet_free(&pkt);
    frame_count++;
    
    if (frame_count % 30 == 0) {
        UtilityFunctions::print("RTMPStreamer: Sent frame ", frame_count, " (", encoded_frame.size(), " bytes, ", (is_keyframe ? "keyframe" : "delta"), ")");
    }
    
    return true;
}

void RTMPStreamer::stop() {
    if (!is_streaming) {
        return;
    }

    if (format_ctx) {
        av_write_trailer(format_ctx);

        if (format_ctx->pb) {
            avio_closep(&format_ctx->pb);
        }

        avformat_free_context(format_ctx);
        format_ctx = nullptr;
    }

    video_stream = nullptr;
    codec_ctx = nullptr;
    is_streaming = false;

    UtilityFunctions::print("RTMPStreamer: Stopped streaming (", frame_count, " frames sent)");
}