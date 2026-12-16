extends SceneTree

const Scene = preload("res://scenes/world.tscn")
var failures := 0


func _initialize() -> void:
	call_deferred("run")


func check(ok: bool, what: String) -> void:
	if not ok:
		push_error(what)
		failures += 1


func run() -> void:
	var view := Scene.instantiate()
	view.managed_mode = true
	root.add_child(view)
	current_scene = view
	var w: XYWorld = view._world
	check(w.create_configured_world("425729344589",Vector2i(256,256),32,10).is_empty(),"world")
	view._publish_world()
	var p := Vector2i(128,128)
	view.select_at(Vector2(p))
	check(w.climate_info(p).seconds==0,"sem observação inicial")
	check(w.air_command(p,"gas",4,1e7,p),"vapor")
	check(w.thermal_activate(p),"superfície")
	for i in 3600:
		w.lab_control("step")
	var d := w.climate_info(p)
	check(d.cloud>0 and d.rain_mm>0 and d.seconds==60 and abs(d.error)<1e-9*d.incident,"clima")
	for mode in range(40,47):
		view._change_mode(mode)
		check(w.environment_map(mode).pixels.size()==256,"mapa")
		await process_frame
	check(d==w.climate_info(p),"independência")
	print("XY_SMOKE ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
