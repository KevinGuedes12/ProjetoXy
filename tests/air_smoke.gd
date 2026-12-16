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
	view._show_lab(true)
	view._lab._tabs.current_tab = 6
	var lab = view._lab._air
	var a := Vector2i(128,128)
	var b := Vector2i(160,128)
	view.select_at(Vector2(a))
	lab.pick_target = true
	view.select_at(Vector2(b))
	var old := w.air_info(a,false)
	lab.gas.select(3)
	lab.amount.value = 1000000
	lab.run()
	check(w.air_info(a,false).gases[3][0] > old.gases[3][0],"add CO2")
	check(w.air_command(a,"heat",0,1e11,b),"heat")
	check(w.air_command(a,"transfer",0,10000,b),"transfer")
	check(w.air_command(a,"pressure",0,105000,b),"pressure")
	check(w.thermal_activate(a),"contact")
	for i in 300:
		w.lab_control("step")
	for mode in range(24,31):
		view._change_mode(mode)
		check(w.environment_map(mode).pixels.size()==256,"air map")
		await process_frame
	lab.refresh(1)
	check(lab.reading.text.contains("CO₂") and lab.balance.text.contains("passos"),"laboratory")
	var after := w.air_info(a,true)
	check(after.steps == 1 and absf(after.east) > 0 and after.transported > 0 and absf(after.mass_error)<.001,"balance")
	print("XY_AIR ",JSON.stringify(after))
	if not OS.get_cmdline_user_args().is_empty():
		await RenderingServer.frame_post_draw
		check(root.get_texture().get_image().save_png(OS.get_cmdline_user_args()[0].path_join("ar.png")) == OK,"image")
	print("XY_SMOKE ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
