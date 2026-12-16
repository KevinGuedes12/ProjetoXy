extends SceneTree

const SCENE = preload("res://scenes/universes.tscn")
var directory: String


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	directory = OS.get_cmdline_user_args()[0]
	var menu := SCENE.instantiate()
	menu.storage_directory = directory.path_join("universos")
	root.add_child(menu)
	current_scene = menu
	if Engine.max_fps != 0 or DisplayServer.window_get_vsync_mode() != DisplayServer.VSYNC_DISABLED:
		push_error("Configuração padrão de renderização inesperada")
		quit(1)
		return
	_stamp("generation")
	var start := Time.get_ticks_usec()
	menu._start_new("Ensaio controlado", "Medição ambiental", "425729344589")
	while not menu._job.is_empty():
		await process_frame
	if menu._active <= 0:
		quit(2)
		return
	var world: XYWorld = menu._backend
	var initial: Dictionary = world.storage_revisions(menu._active).rows[0]
	print("XY_GENERATION " + JSON.stringify({"wall_ms": (Time.get_ticks_usec() - start) / 1000.0,
		"native_ms": world.world_info().generation_ms, "initial_bytes": initial.bytes}))
	world.storage_settings(false, 300, 3, 3)
	if not world.lab_control("start"):
		world.lab_control("resume")
	await _measure(world, "unlimited_idle", 0)
	await _measure(world, "120_idle", 120)
	for i in 4:
		if not world.thermal_activate(Vector2i(2048 + 32 * i, 2048)):
			quit(3)
			return
	await _measure(world, "unlimited_active", 0)
	await _measure(world, "120_active", 120)
	current_scene._view.zoom_at(8, Vector2(2048, 2048))
	await _measure(world, "120_camera", 120)
	for i in 100:
		var id := world.chemistry_create(298.15,1)
		if not world.chemistry_add(id,1,1000,false) or not world.chemistry_add(id,5,30,false) or not world.chemistry_enable(id,2,true):
			quit(7)
			return
	if not world.air_command(Vector2i(2048,2048),"gas",3,100000,Vector2i.ZERO):
		quit(8)
		return
	var hydro := world.has_method("water_info")
	if hydro and (world.lab_spawn(1,10,Vector2(20480,20480),10000,Vector3(2,1,0),0)<=0 or not world.call("water_command",Vector2i(2048,2048),"water",1e6,0,0) or not world.call("water_command",Vector2i(2048,2048),"salt",50,0,0)):
		quit(10)
		return
	if world.has_method("soil_add") and not world.call("soil_add",Vector2i(2048,2048),1,100):
		quit(13)
		return
	for rate: int in [1,5,10]:
		world.lab_speed(rate)
		await _measure(world, "full_%dx" % rate, 120)
	world.lab_control("pause")
	var biome: Dictionary = world.call("biome_info",Vector2i(2048,2048)) if world.has_method("biome_info") else {}
	if not biome.is_empty() and not menu._view._terrain.vegetation:
		quit(15)
		return
	var soil: Dictionary = world.call("soil_info",Vector2i(2048,2048)) if world.has_method("soil_info") else {}
	var climate: Dictionary = world.call("climate_info",Vector2i(2048,2048)) if world.has_method("climate_info") else {}
	if not climate.is_empty():
		print("XY_CLIMATE ", JSON.stringify(climate))
	var saved_water: Dictionary = world.call("water_info",Vector2i(2048,2048),false) if hydro else {}
	if hydro:
		print("XY_WATER ",JSON.stringify(world.call("water_info",Vector2i(2048,2048),true)))
	var saved_air := world.air_info(Vector2i(2048,2048),false)
	print("XY_AIR ", JSON.stringify(world.air_info(Vector2i(2048,2048),true)))
	var saved_light: Dictionary = world.call("solar_info") if world.has_method("solar_info") else {}
	var saved_tick: int = world.lab_clock().tick
	_stamp("save")
	start = Time.get_ticks_usec()
	if not menu._start_save("manual"):
		quit(4)
		return
	while not menu._job.is_empty():
		await process_frame
	var saved: Dictionary = world.storage_revisions(menu._active).rows[0]
	print("XY_SAVE " + JSON.stringify({"wall_ms": (Time.get_ticks_usec() - start) / 1000.0,
		"bytes": saved.bytes, "raw_bytes": saved.raw_bytes, "id": saved.id}))
	_stamp("load")
	start = Time.get_ticks_usec()
	menu._load(menu._active, saved.id)
	while not menu._job.is_empty():
		await process_frame
	print("XY_LOAD " + JSON.stringify({"wall_ms": (Time.get_ticks_usec() - start) / 1000.0,
		"restored_tick": world.lab_clock().tick}))
	if saved_tick != world.lab_clock().tick or (not saved_light.is_empty() and saved_light != world.call("solar_info")):
		quit(6)
		return
	if saved_air != world.air_info(Vector2i(2048,2048),false) or world.chemistry_ids().size() != 100:
		quit(9)
		return
	if not biome.is_empty() and biome != world.call("biome_info",Vector2i(2048,2048)):
		quit(16)
		return
	if not soil.is_empty() and soil != world.call("soil_info",Vector2i(2048,2048)):
		quit(14)
		return
	if not climate.is_empty() and climate != world.call("climate_info",Vector2i(2048,2048)):
		quit(12)
		return
	if hydro and saved_water != world.call("water_info",Vector2i(2048,2048),false):
		quit(11)
		return
	if world.thermal_statistics().regions != 4:
		quit(5)
		return
	print("XY_SMOKE PASS")
	quit()


func _measure(world: XYWorld, phase: String, cap: int) -> void:
	Engine.max_fps = cap
	await create_timer(1.0).timeout
	_stamp(phase)
	var times := PackedFloat64Array()
	var start := Time.get_ticks_usec()
	var previous := start
	var tick: int = world.lab_clock().tick
	while previous - start < 4_000_000:
		if phase == "120_camera":
			var t := (previous - start) / 1e6
			var view = current_scene._view
			view.zoom_at(8 + 4 * sin(TAU * t), view._camera.position)
			view.pan_by(Vector2(400, 120) * (sin(PI * t) - sin(PI * maxf(0, t - 1.0 / 120.0))))
		await process_frame
		var now := Time.get_ticks_usec()
		times.append((now - previous) / 1000.0)
		previous = now
	var seconds := (previous - start) / 1e6
	times.sort()
	var fraction := maxi(1, ceili(times.size() * 0.01))
	var tail := 0.0
	for i in range(times.size() - fraction, times.size()):
		tail += times[i]
	print("XY_RENDER " + JSON.stringify({"phase": phase, "fps": times.size() / seconds,
		"one_percent_low": 1000.0 * fraction / tail, "mean_ms": seconds * 1000.0 / times.size(),
		"p99_ms": times[ceili(0.99 * times.size()) - 1], "ticks_s": (world.lab_clock().tick - tick) / seconds}))


func _stamp(phase: String) -> void:
	var marker := FileAccess.open(directory.path_join("game-phase.txt"), FileAccess.WRITE)
	if marker != null:
		marker.store_line(phase)
