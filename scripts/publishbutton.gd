extends Button

@export var target_script_path: NodePath

func _ready():
	pressed.connect(_on_pressed)

func _on_pressed():
	var target = get_node(target_script_path)
	if target and target.has_method("_on_button_ping_pressed"):
		target._on_button_ping_pressed()
