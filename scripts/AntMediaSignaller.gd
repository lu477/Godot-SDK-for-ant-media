extends Node

var _log_label: RichTextLabel

# RTMP streaming components
var viewport_capturer: ViewportCapturer
var h264_encoder: H264Encoder
var rtmp_streamer: RTMPStreamer
var last_log_time: float = 0.0
var frames_sent: int = 0

# Camera
var camera_feed: CameraFeed
var camera_texture_rect: TextureRect
var capture_mode: String = "viewport"  # "viewport" or "camera"

@export var log_label_path: NodePath
@export var rtmp_url: String = "rtmp://test.antmedia.io/godotTest/test123"
@export var camera_display_path: NodePath  # Path to TextureRect for camera
@export var source_dropdown_path: NodePath  # Path to OptionButton

var source_dropdown: OptionButton

func log_message(message: String):
	var time = "[color=#aaaaaa]%s[/color] " % Time.get_time_string_from_system()
	var line = time + message + "\n"
	if _log_label:
		_log_label.append_text(line)
		_log_label.scroll_to_line(_log_label.get_line_count() - 1)
	else:
		print(line)

func _ready():
	if log_label_path != NodePath():
		_log_label = get_node_or_null(log_label_path)
	
	# Get camera display
	if camera_display_path != NodePath():
		camera_texture_rect = get_node_or_null(camera_display_path)
	
	# Setup dropdown
	if source_dropdown_path != NodePath():
		source_dropdown = get_node_or_null(source_dropdown_path)
		if source_dropdown:
			source_dropdown.clear()
			source_dropdown.add_item("Viewport Capture", 0)
			
			# Add available cameras
			var camera_count = CameraServer.get_feed_count()
			log_message("Found %d cameras" % camera_count)
			for i in range(camera_count):
				var feed = CameraServer.get_feed(i)
				source_dropdown.add_item("Camera: " + feed.get_name(), i + 1)
			
			source_dropdown.selected = 0
			source_dropdown.item_selected.connect(_on_source_changed)
	
	# Initialize viewport capturer
	viewport_capturer = ViewportCapturer.new()
	add_child(viewport_capturer)
	viewport_capturer.set_target_viewport(get_viewport())
	log_message("ViewportCapturer initialized")
	
	# Initialize H264 encoder
	h264_encoder = H264Encoder.new()
	log_message("H264Encoder created")
	
	# Initialize RTMP streamer
	rtmp_streamer = RTMPStreamer.new()
	log_message("RTMPStreamer created")
	log_message("Ready to stream! Select source and press button to start.")

func _on_source_changed(index: int):
	if index == 0:
		# Viewport capture
		capture_mode = "viewport"
		log_message("Switched to Viewport Capture")
		
		# Hide camera display
		if camera_texture_rect:
			camera_texture_rect.visible = false
		
		# Deactivate camera if active
		if camera_feed:
			camera_feed.set_active(false)
			camera_feed = null
	else:
		# Camera capture
		capture_mode = "camera"
		var camera_index = index - 1
		camera_feed = CameraServer.get_feed(camera_index)
		
		if camera_feed:
			camera_feed.set_active(true)
			log_message("Switched to Camera: " + camera_feed.get_name())
			
			# Show camera in TextureRect
			if camera_texture_rect:
				camera_texture_rect.texture = camera_feed.get_texture(CameraServer.FEED_RGBA_IMAGE)
				camera_texture_rect.visible = true
		else:
			log_message("Failed to activate camera!")

func _process(delta):
	# Encode and stream frames
	if viewport_capturer and viewport_capturer.is_capturing_active() and h264_encoder and h264_encoder.is_encoder_initialized():
		var yuv_frame = viewport_capturer.get_yuv_frame()
		if yuv_frame.size() > 0:
			var encoded_frame = h264_encoder.encode_frame(yuv_frame)
			if encoded_frame.size() > 0 and rtmp_streamer and rtmp_streamer.is_active():
				var is_keyframe = h264_encoder.last_frame_was_keyframe()
				rtmp_streamer.send_frame(encoded_frame, is_keyframe)
				frames_sent += 1
	# Log stats every 5 seconds
	var current_time = Time.get_ticks_msec() / 1000.0
	if current_time - last_log_time >= 5.0:
		if frames_sent > 0:
			var fps = frames_sent / 5.0
			log_message("Streaming stats: %d frames sent (%.1f fps)" % [frames_sent, fps])
			frames_sent = 0
		last_log_time = current_time

# Button Press - Start RTMP streaming
func _on_button_ping_pressed():
	if viewport_capturer and not viewport_capturer.is_capturing_active():
		viewport_capturer.start_capture(30)
		log_message("Started capturing at 30 FPS (mode: %s)" % capture_mode)
		
		var width = viewport_capturer.get_frame_width()
		var height = viewport_capturer.get_frame_height()
		
		if h264_encoder.initialize(width, height, 30, 500):  # 500 kbps
			log_message("H264 Encoder initialized (%dx%d @ 30fps, 500kbps)" % [width, height])
		else:
			log_message("Failed to initialize H264 Encoder!")
			return
		
		if rtmp_streamer.initialize(rtmp_url, width, height, 30, 500):  # 500 kbps
			log_message("RTMP Streamer initialized to: " + rtmp_url)
			log_message("Stream should be live at: https://test.antmedia.io/godotTest/play.html?name=test123")
		else:
			log_message("Failed to initialize RTMP Streamer!")
			return
	else:
		log_message("Already streaming!")
