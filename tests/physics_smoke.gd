extends SceneTree

const WorldView = preload("res://scripts/world_view.gd")
const WORLD_SCENE = preload("res://scenes/world.tscn")

var _errors := 0
var _output := ""


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_output = args[0]
	var scene: WorldView = WORLD_SCENE.instantiate()
	scene.initial_seed = "425729344589"
	root.add_child(scene)
	current_scene = scene
	var expires := Time.get_ticks_msec() + 30000
	while scene.generation_in_progress() and Time.get_ticks_msec() < expires:
		await process_frame
	var world: XYWorld = scene._world
	var info := world.world_info()
	if not _check(not info.is_empty(), "Mundo publicado"):
		quit(1)
		return
	print("XY_GENERATION " + JSON.stringify({"ms": info.generation_ms, "terrain_bytes": info.estimated_terrain_bytes,
		"seed": info.seed}))

	var site := _dry_site(world)
	var saved := world.inspect_cell(Vector2i(site))
	var geology := world.inspect_matter(Vector2i(site))
	var point := site * float(info.metres_per_cell)
	scene.zoom_at(9.0, scene._camera.position)
	scene._camera.position = site
	_stamp("lab")
	var toggle: Button = scene.get_node("%LabButton")
	toggle.button_pressed = true
	scene.select_at(site)
	var lab := scene._lab
	lab._height.value = 20.0
	await create_timer(0.15).timeout
	await _capture("laboratorio-controles.png")
	lab._spawn()
	var id: int = lab._selected
	_check(id > 0 and lab._tabs.current_tab == 1, "Laboratório cria corpo e abre inspeção")
	_check(world.lab_clock().tick == 0 and world.lab_clock().state == "paused", "Relógio começa pausado")
	_check(world.lab_control("step") and world.lab_clock().tick == 1, "Tick manual pelo bridge")
	var body := world.lab_body(id)
	_check(body.height < 20.0 and body.vz < 0.0 and absf(body.vx) < 1e-12, "Queda vertical e altura observável")
	_check(body.mass == 10.0 and is_equal_approx(body.weight, 98.1), "Inspeção SI")
	await create_timer(0.15).timeout
	_check(lab._inspection.text.contains("98.100 N") and lab._altimeter.value > 0, "Indicador e inspeção renderizados")
	lab._force[0].value = 50.0
	lab._apply()
	_check(world.lab_body(id).pending_force.x == 50.0, "Força experimental agendada")
	_check(world.lab_control("step") and world.lab_body(id).pending_force == Vector3.ZERO, "Consumo único da força")
	for tick in 80:
		world.lab_control("step")
	await create_timer(0.15).timeout
	await _capture("laboratorio-inspecao.png")
	lab._remove()
	_check(world.lab_body(id).is_empty() and world.lab_events().back().operation == "removed", "Remoção auditada")

	var reference := PackedFloat64Array()
	var caps := [0] if _output.is_empty() else [30, 60, 144]
	for cap: int in caps:
		if cap > 0:
			Engine.max_fps = cap
		for rate: int in [1, 5, 10]:
			var experiment := world.lab_spawn(1, 10.0, point, 100.0, Vector3(2, 1, 0), 0)
			_check(experiment > 0 and world.lab_force(experiment, Vector3(10, 0, 0)), "Preparação do ensaio")
			var target: int = world.lab_clock().tick + 120
			_check(world.lab_run_until(target, rate), "Execução até tick-alvo")
			var frames := 0
			var start_usec := Time.get_ticks_usec()
			while world.lab_clock().state == "running" and Time.get_ticks_usec() - start_usec < 8_000_000:
				await process_frame
				frames += 1
				if frames % 10 == 0:
					scene.pan_by(Vector2(0.65, -0.25))
			var elapsed := (Time.get_ticks_usec() - start_usec) / 1_000_000.0
			scene._camera.position = site
			var clock := world.lab_clock()
			var reading := world.lab_body(experiment)
			var signature := PackedFloat64Array([reading.x, reading.y, reading.z, reading.vx, reading.vy, reading.vz,
				reading.mechanical])
			_check(clock.tick == target and clock.state == "paused", "Comparação exatamente após 120 ticks")
			_check(absf(reading.vz + 19.62) < 1e-10, "Resultado de queda livre")
			if reference.is_empty():
				reference = signature
			_check(signature == reference, "Estado físico invariável com FPS, câmera e velocidade")
			print("XY_DETERMINISM " + JSON.stringify({"cap": cap, "rate": rate, "ticks": 120,
				"observed_fps": frames / elapsed, "state": Array(signature)}))
			world.lab_remove(experiment)
	_check(world.inspect_cell(Vector2i(site)) == saved and world.inspect_matter(Vector2i(site)) == geology,
		"Geografia e geologia preservadas após os experimentos")

	if not _output.is_empty():
		Engine.max_fps = 120
		for count: int in [1, 100, 1000, 10000]:
			await _measure(world, point, count, 1)
		await _measure(world, point, 10000, 10)
	_check(world.lab_control("reset") and world.lab_clock().bodies == 0, "Reiniciar limpa o experimento")
	if _errors == 0:
		print("XY_SMOKE PASS")
	quit(0 if _errors == 0 else 1)


func _measure(world: XYWorld, point: Vector2, count: int, rate: int) -> void:
	world.lab_control("reset")
	if world.lab_clock().pending > 0:
		world.lab_speed(1)
		world.lab_control("resume")
		var deadline := Time.get_ticks_msec() + 5000
		while world.lab_clock().pending > 0:
			if not _check(Time.get_ticks_msec() < deadline, "Fila do ensaio anterior processada antes da medição"):
				break
			await process_frame
		world.lab_control("pause")
	var population := str(count) if rate == 1 else "%d_x%d" % [count, rate]
	_stamp("setup_" + population)
	for index in count:
		var offset := Vector2(index % 100 - 50, floori(index / 100.0) - 50) * 1.5
		world.lab_spawn(1, 10.0, point + offset, 0.0, Vector3.ZERO, 0)
	_check(world.lab_clock().bodies == count, "População completa para a medição")
	world.lab_speed(rate)
	world.lab_control("resume")
	await create_timer(0.7).timeout
	_stamp("physics_" + population)
	var start_usec := Time.get_ticks_usec()
	var start_tick: int = world.lab_clock().tick
	var render_time := Vector2.ZERO
	var frame_setup := 0.0
	var native_tick_ms := 0.0
	var frames := 0
	var viewport := root.get_viewport_rid()
	while Time.get_ticks_usec() - start_usec < 1_600_000:
		await process_frame
		frame_setup += RenderingServer.get_frame_setup_time_cpu()
		render_time.x += RenderingServer.viewport_get_measured_render_time_cpu(viewport)
		render_time.y += RenderingServer.viewport_get_measured_render_time_gpu(viewport)
		native_tick_ms += float(world.lab_clock().tick_ms)
		frames += 1
	var elapsed := (Time.get_ticks_usec() - start_usec) / 1_000_000.0
	var clock := world.lab_clock()
	var ticks_per_second: float = (clock.tick - start_tick) / elapsed
	print("XY_RENDER " + JSON.stringify({"bodies": count, "fps": frames / elapsed,
		"ticks_per_s": ticks_per_second, "requested": clock.requested, "effective": ticks_per_second / 60.0,
		"mean_tick_ms_sampled": native_tick_ms / frames, "render_cpu_ms": (frame_setup + render_time.x) / frames,
		"render_gpu_ms": render_time.y / frames, "pending_ticks": clock.pending}))
	world.lab_control("pause")


func _dry_site(world: XYWorld) -> Vector2:
	for radius in range(0, 1792, 32):
		for angle in 12:
			var point := Vector2(2048, 2048) + Vector2.from_angle(TAU * angle / 12.0) * radius
			var sample := world.inspect_cell(Vector2i(point))
			if not sample.is_empty() and not sample.wet and float(sample.slope) < 12.0:
				return point.floor() + Vector2(0.5, 0.5)
	return Vector2(2048.5, 2048.5)


func _stamp(phase: String) -> void:
	if not _output.is_empty():
		var marker := FileAccess.open(_output.path_join("game-phase.txt"), FileAccess.WRITE)
		if marker != null:
			marker.store_line(phase)


func _capture(name: String) -> void:
	if _output.is_empty():
		return
	await RenderingServer.frame_post_draw
	_check(root.get_texture().get_image().save_png(_output.path_join(name)) == OK, "Captura " + name)


func _check(passes: bool, caption: String) -> bool:
	if not passes:
		_errors += 1
		push_error(caption)
	return passes
