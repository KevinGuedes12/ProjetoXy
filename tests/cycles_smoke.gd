extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var out:=""
var failures:=0

func _initialize() -> void:
	call_deferred("run")

func check(ok: bool,what: String) -> void:
	if not ok:
		push_error(what)
		failures+=1

func advance(w: XYWorld,goal: int) -> void:
	check(w.turbo(true,goal) and w.lab_control("start"),"avanço")
	while w.lab_clock().state=="running":
		await process_frame
	check(w.lab_clock().tick==goal and w.lab_clock().error.is_empty(),"parada")
	w.turbo(false,0)

func shot(label: String) -> void:
	if out.is_empty(): return
	await create_timer(.3).timeout
	await RenderingServer.frame_post_draw
	check(root.get_texture().get_image().save_png(out.path_join(label+".png"))==OK,"captura")

func run() -> void:
	if not OS.get_cmdline_user_args().is_empty(): out=OS.get_cmdline_user_args()[0]
	var v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	var w: XYWorld=v._world
	var shape:=Vector2i(256,256)
	check(w.create_configured_world("425729344589",shape,32,10,100).is_empty(),"criação")
	v._publish_world()
	check(v.MODES.size()==75 and v.LEGENDS.size()==75,"navegação")
	await advance(w,216000)
	var chosen:=Vector2i.ZERO
	var wet:=0.
	for y in range(4,256,8):
		for x in range(4,256,8):
			var p:=Vector2i(x,y)
			var s:=w.soil_info(p)
			if s.ph>=0 and s.moisture>wet:
				wet=s.moisture
				chosen=p
	check(wet>0,"poros líquidos")
	v.zoom_at(4.65,Vector2(128,128))
	v._camera.position=(Vector2(chosen)-Vector2(46,0)).clamp(Vector2(73,83),Vector2(131,173))
	v.select_at(Vector2(chosen))
	v.dock.open("soil")
	for mode in range(58,75):
		v._change_mode(mode)
		var map:=w.environment_map(mode)
		check(map.size==shape and map.pixels.size()==4*shape.x*shape.y,"mapa %d"%mode)
		check(v._thermal_cell.text.contains("Bacia"),"inspeção %d"%mode)
		if mode in [58,60,62,63,73]:
			await process_frame
			v.get_node("%CellScroll").scroll_vertical=0
			await shot("natural-"+str(mode))
	v.dock.open("habitat")
	v._change_mode(57)
	check(v._thermal_cell.text.contains("Histórico químico"),"estabilidade")
	await process_frame
	v.get_node("%CellScroll").scroll_vertical=0
	await shot("natural-57")
	# A second natural sample, with exposed accessory minerals.
	v.queue_free()
	await process_frame
	v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	w=v._world
	check(w.create_configured_world("832173",shape,32,10,100).is_empty(),"amostra mineral")
	v._publish_world()
	await advance(w,216000*12)
	var phosphorus:=0.
	for y in range(4,256,8):
		for x in range(4,256,8):
			var p:=Vector2i(x,y)
			var s:=w.soil_info(p)
			if s.elements[4][3]/s.area>phosphorus:
				phosphorus=s.elements[4][3]/s.area
				chosen=p
	check(phosphorus>0,"fósforo disponível")
	print("XY_P ",phosphorus)
	v.zoom_at(4.65,Vector2(128,128))
	v._camera.position=(Vector2(chosen)-Vector2(46,0)).clamp(Vector2(73,83),Vector2(131,173))
	v.select_at(Vector2(chosen))
	v.dock.open("soil")
	for mode in [61,67,72,74]:
		v._change_mode(mode)
		await process_frame
		v.get_node("%CellScroll").scroll_vertical=0
		await shot("natural-832173-"+str(mode))
	# Separate demonstration after the natural survey. Only pure water enters.
	v.queue_free()
	await process_frame
	v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	w=v._world
	check(w.create_configured_world("425729344589",shape,32,10,100).is_empty(),"demonstração")
	v._publish_world()
	var visited:={}
	for y in range(16,240,16):
		for x in range(16,240,16):
			var point:=Vector2i(x,y)
			var d:=w.soil_info(point)
			if not visited.has(d.id):
				visited[d.id]=point
				check(w.water_command(point,"water",d.area*8000.,0,0),"aporte controlado")
	await advance(w,216000*12)
	var largest:=0.
	for p: Vector2i in visited.values():
		var info:=w.soil_info(p)
		if info.deep/info.area>largest:
			largest=info.deep/info.area
			chosen=p
	print("XY_DEEP ",largest)
	check(largest>0,"percolação")
	v.zoom_at(4.65,Vector2(128,128))
	v._camera.position=(Vector2(chosen)-Vector2(46,0)).clamp(Vector2(73,83),Vector2(131,173))
	v.select_at(Vector2(chosen))
	v.dock.open("water")
	for mode in [58,59,61,67]:
		v._change_mode(mode)
		await process_frame
		v.get_node("%CellScroll").scroll_vertical=0
		await shot("controlado-"+str(mode))
	print("XY_SMOKE ","PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
