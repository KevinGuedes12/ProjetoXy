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
	view._show_lab(true)
	view._lab._tabs.current_tab=8
	view.select_at(Vector2(p))
	var panel=view._lab._soil
	panel.apply()
	check(w.soil_info(p).inputs[1]==10,"entrada de nitrato")
	check(w.water_command(p,"water",1.e6,0,0),"água")
	for j in 1800:
		w.lab_control("step")
	for mode in range(47,55):
		view._change_mode(mode)
		check(w.environment_map(mode).pixels.size()==256,"mapa")
		await process_frame
	panel.refresh(1)
	var d:=w.soil_info(p)
	check(d.elements.size()==10 and d.steps==3 and panel.data.text.contains("Matriz"),"solo")
	print("XY_SMOKE ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
