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
	view._lab._tabs.current_tab = 7
	var lab = view._lab._water
	var a := Vector2i(128,128)
	view.select_at(Vector2(a))
	var initial := w.water_info(a,true)
	check(absf(initial.initial-initial.map_water)<maxf(1,initial.initial)*1e-10,"estoque inicial")
	lab.amount.value = 1e6
	lab.run()
	check(w.water_command(a,"salt",100,0,0),"sal")
	check(w.air_command(a,"gas",4,1e7,a),"vapor")
	check(w.thermal_activate(a),"superfície")
	for i in 600:
		w.lab_control("step")
	var one := w.water_info(a,true)
	check(one.condensed>0 and one.rained==0,"condensado separado")
	lab.refresh(1)
	for mode in range(31,40):
		view._change_mode(mode)
		check(w.environment_map(mode).pixels.size()==256,"mapa")
		await process_frame
	for i in 1200:
		w.lab_control("step")
	lab.refresh(1)
	var after := w.water_info(a,true)
	var twin := XYWorld.new()
	check(twin.create_configured_world("425729344589",Vector2i(256,256),32,10).is_empty(),"segundo mundo")
	check(twin.water_command(a,"water",1e6,0,0) and twin.water_command(a,"salt",100,0,0),"mesma água")
	check(twin.air_command(a,"gas",4,1e7,a) and twin.thermal_activate(a),"mesmo ar")
	for i in 1800:
		if i % 300 == 0:
			view.zoom_at(4.0+i/500.0,Vector2(128,128))
			view.pan_by(Vector2(2,-1))
			await process_frame
		twin.lab_control("step")
	check(w.water_info(a,false)==twin.water_info(a,false) and w.air_info(a,false)==twin.air_info(a,false),"câmera independe da física")
	view._change_mode(33)
	view._update_thermal_cell()
	await process_frame
	check(after.steps==3 and after.rained>0 and after.infiltrated>0,"ciclo")
	check(absf(after.mass_error)<1e-10*after.mass and absf(after.energy_error)<1e-10*after.energy,"conservação")
	check(lab.reading.text.contains("Bacia") and lab.history.size()>=2,"painel e gráfico")
	print("XY_WATER ",JSON.stringify(after))
	if not OS.get_cmdline_user_args().is_empty():
		await RenderingServer.frame_post_draw
		check(root.get_texture().get_image().save_png(OS.get_cmdline_user_args()[0].path_join("agua.png")) == OK,"image")
	lab.op.select(6)
	lab.amount.value = -250.0
	lab.run()
	var frozen := w.water_info(a,false)
	check(frozen.ice>after.ice and frozen.liquid>0,"gelo parcial pela bancada")
	lab.amount.value = 250.0
	lab.run()
	check(absf(w.water_info(a,false).ice-after.ice)<0.01,"degelo pela bancada")
	print("XY_SMOKE ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
