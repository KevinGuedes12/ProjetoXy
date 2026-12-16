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
	var b := w.biome_info(p)
	var air := w.air_info(p,false)
	var light := w.solar_cell(p)
	var soil := w.soil_info(p)
	var water := w.water_info(p,false)
	var origin := Vector2i(96,96)
	var dim := Vector2i(32,32)
	var size := dim*16
	var pixels := w.landscape_pixels(origin,dim,size,false)
	check(b.potential and not b.consolidated and b.elapsed == 0,"Estimativa")
	check(pixels.size()==size.x*size.y*4,"pixels")
	check(w.environment_map(55).is_empty(),"separação dos mapas")
	check(w.landscape_pixels(-origin,dim,size,true).is_empty(),"limites")
	for fps in [0,120]:
		Engine.max_fps=fps
		for mode in [55,5,41,0]:
			view._change_mode(mode)
			view.zoom_at(18,Vector2(p))
			view.pan_by(Vector2(12,8))
			await process_frame
		var button: CheckButton = view.get_node("%Vegetation")
		button.button_pressed=false
		await process_frame
		check(not view._terrain.vegetation,"desligar")
		button.button_pressed=true
		for i in 6:
			await process_frame
		check(view._terrain.rendered_chunks()>0 and view._terrain.vegetation,"detalhe")
		check(pixels==w.landscape_pixels(origin,dim,size,false),"determinismo")
		check(b==w.biome_info(p) and air==w.air_info(p,false) and light==w.solar_cell(p),"atmosfera")
		check(soil==w.soil_info(p) and water==w.water_info(p,false),"matéria")
	print("XY_SMOKE ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
