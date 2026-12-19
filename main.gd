extends Node3D
@onready var origin = $XROrigin3D
var xr_active = false
func _ready():
	var xr = XRServer.find_interface("OpenXR")
	if xr and xr.is_initialized():
		get_viewport().use_xr = true
		DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
		xr_active = true
	var light = DirectionalLight3D.new()
	light.rotation_degrees = Vector3(-55, -25, 0)
	add_child(light)
	var env = WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.18, 0.25, 0.35)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.7, 0.75, 0.85)
	add_child(env)
	box(Vector3(0,-0.1,0), Vector3(30,0.2,30), Color(0.3,0.32,0.34), self)
	for i in range(8):
		box(Vector3(-5,1,-2-i*2), Vector3(2,2,1.8), Color(0.4,0.25,0.17), self)
		box(Vector3(5,1,-2-i*2), Vector3(2,2,1.8), Color(0.35,0.38,0.4), self)
	box(Vector3(0,1,-4), Vector3(0.6,0.6,0.6), Color(0.1,0.8,0.4), self)
	for hand in [$XROrigin3D/Left,$XROrigin3D/Right]:
		box(Vector3.ZERO, Vector3(0.07,0.07,0.12), Color(0.2,0.7,0.9), hand)
	var label = Label3D.new()
	label.text = "OPERATION RUHRGEBIET\n" + ("OpenXR aktiv" if xr_active else "OpenXR nicht aktiv")
	label.position = Vector3(0,2,-3)
	label.font_size = 64
	label.pixel_size = 0.003
	add_child(label)
	if not xr_active:
		var camera = Camera3D.new()
		camera.position = Vector3(0,1.65,2)
		add_child(camera)
		camera.make_current()
func box(pos: Vector3, dimensions: Vector3, color: Color, parent: Node3D):
	var mesh = MeshInstance3D.new()
	mesh.mesh = BoxMesh.new()
	mesh.mesh.size = dimensions
	var mat = StandardMaterial3D.new()
	mat.albedo_color = color
	mesh.material_override = mat
	mesh.position = pos
	parent.add_child(mesh)
