extends SceneTree

const WorldView = preload("res://scripts/world_view.gd")
const ExperimentView = preload("res://rendering/experiment_view.gd")
const WORLD_SCENE = preload("res://scenes/world.tscn")
const SITE := Vector2(2049.5, 2049.5)

var _failures := 0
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
	await _wait_world(scene)
	var world: XYWorld = scene._world
	var info := world.world_info()
	if not _check(not info.is_empty(), "O mundo padrão é publicado"):
		quit(1)
		return
	print("XY_GENERATION " + JSON.stringify({"ms": info.generation_ms, "terrain_bytes": info.estimated_terrain_bytes,
		"seed": info.seed, "cells": info.size_cells.x * info.size_cells.y}))
	var point := Vector2i(SITE)
	var old := world.inspect_cell(point)
	var geology := world.inspect_matter(point)
	_check(not world.thermal_cell(point).active, "A ativação térmica começa vazia")
	scene.zoom_at(8.0, SITE)
	scene._camera.position = SITE
	scene._show_lab(true)
	scene._lab._tabs.current_tab = 3
	scene.select_at(SITE)
	var screen := scene._lab._thermal
	screen._setup_ice()
	screen._heat(false)
	var reading := world.thermal_report(screen._a, 0)
	_check(is_equal_approx(reading.a.kelvin, 273.15) and reading.a.solid == 0.5 and reading.a.liquid == 0.5,
		"Comando visual contabiliza meia fusão")
	screen._show_page(1)
	await create_timer(0.45).timeout
	_check(screen._reading.text.contains("0.5000 kg"), "A leitura visual exibe frações de fase")
	await _capture("mudanca-de-fase.png")
	screen._activate()
	var cell := world.thermal_cell(point)
	_check(cell.active and not cell.layers.is_empty(), "Chunk ativado pelo laboratório")
	var nw: float = world.inspect_cell(Vector2i(2032, 2032)).temperature_kelvin
	var ne: float = world.inspect_cell(Vector2i(2064, 2032)).temperature_kelvin
	var sw: float = world.inspect_cell(Vector2i(2032, 2064)).temperature_kelvin
	var se: float = world.inspect_cell(Vector2i(2064, 2064)).temperature_kelvin
	var weight := 17.0 / 32.0
	var interpolated := lerpf(lerpf(nw, ne, weight), lerpf(sw, se, weight), weight)
	_check(absf(cell.layers[0].kelvin - interpolated) < 1e-9, "Temperatura inicial interpola a estimativa procedural")
	_check(not world.thermal_cell(Vector2i(10, 10)).active, "Outros chunks continuam como estimativas")
	for mode in range(15, 20):
		scene._change_mode(mode)
		await process_frame
		if mode in [16, 19]:
			_check(world.thermal_tiles(mode == 19).size() == 1 and scene._terrain._thermal_tiles.size() == 1,
				"Textura gerada sob demanda para região ativa")
		else:
			_check(world.map_pixels(Vector2i(2048, 2048), Vector2i(32, 32), Vector2i(32, 32), mode).size() == 4096,
				"Mapa térmico de referência consultável")
	scene._change_mode(16)
	scene._camera.position = Vector2(2064, 2064)
	scene._show_detail(true, 3)
	await create_timer(0.4).timeout
	_check(scene._thermal_stats.text.contains("Terreno térmico ativo") and scene._thermal_cell.text.contains("região ativa"),
		"Estatísticas e inspeção distinguem a região ativa")
	await _capture("mapa-termico.png")

	var reference := PackedFloat64Array()
	var limits := [0] if _output.is_empty() else [30, 60, 144]
	_stamp("determinism")
	scene._show_lab(true)
	scene._lab._tabs.current_tab = 3
	for fps: int in limits:
		if fps > 0:
			Engine.max_fps = fps
		for rate: int in [1, 5, 10]:
			screen._setup_conduction()
			var pulse: int = world.lab_clock().tick
			var steps_before: int = world.thermal_statistics().steps
			if not _check(world.lab_run_until(pulse + 180, rate), "Executa até o mesmo número de ticks"):
				continue
			var frames := 0
			var began := Time.get_ticks_usec()
			while world.lab_clock().state == "running" and Time.get_ticks_usec() - began < 9_000_000:
				await process_frame
				frames += 1
				if frames % 10 == 0:
					scene.pan_by(Vector2(3.5, -2.25))
			var elapsed := (Time.get_ticks_usec() - began) / 1_000_000.0
			var clock := world.lab_clock()
			var result := world.thermal_report(screen._a, screen._b)
			var sample := PackedFloat64Array([result.a.kelvin, result.b.kelvin, result.conducted, result.energy.final])
			_check(clock.tick == pulse + 180 and world.thermal_statistics().steps == steps_before + 3,
				"Três passos térmicos em 180 ticks, mesmo com mudança de câmera")
			_check(result.seconds == 3 and result.a.celsius < 80 and result.b.celsius > 20,
				"Condução progressiva e tempo simulado")
			if reference.is_empty():
				reference = sample
			_check(reference == sample, "Mesmos resultados com FPS e velocidade diferentes")
			print("XY_THERMAL_DETERMINISM " + JSON.stringify({"cap": fps, "rate": rate, "ticks": 180,
				"observed_fps": frames / elapsed, "sample": Array(sample)}))
			scene._camera.position = SITE
	_check(world.inspect_cell(point) == old and world.inspect_matter(point) == geology, "Mesma geologia e hidrografia depois do laboratório")
	_check(world.thermal_statistics().conducted > 0,
		"O terreno conduz calor enquanto a câmera se move")

	if not _output.is_empty():
		Engine.max_fps = 120
		await _verify_arrows(scene)
		screen._setup_conduction()
		screen._show_page(2)
		var target: int = world.lab_clock().tick + 60 * 16
		_check(world.lab_run_until(target, 5), "Ensaio para os gráficos")
		var deadline := Time.get_ticks_msec() + 8000
		while world.lab_clock().state == "running" and Time.get_ticks_msec() < deadline:
			await process_frame
		_check(world.lab_clock().tick == target and world.lab_clock().state == "paused", "O gráfico termina no tick solicitado")
		_check(screen._history.size() >= 2 and screen._history.size() <= 120, "Histórico gráfico limitado")
		for i in 5:
			screen._kind.select(i)
			screen._refresh_plot()
			await process_frame
		screen._kind.select(0)
		screen._refresh_plot()
		await _capture("conducao-grafico.png")
		for count: int in [1, 4, 16]:
			await _measure(scene, count)

	_stamp("regeneration")
	scene.regenerate("17")
	await _wait_world(scene)
	_check(world.world_info().get("seed") == "17" and world.thermal_statistics().regions == 0 and
		world.thermal_report(0, 0).totals.reservoirs == 0, "Regeneração substitui o estado térmico com segurança")
	if _failures == 0:
		print("XY_SMOKE PASS")
	quit(0 if _failures == 0 else 1)


func _measure(scene: WorldView, target: int) -> void:
	var world: XYWorld = scene._world
	scene._show_lab(false)
	world.thermal_reset()
	world.lab_speed(1)
	world.lab_control("resume")
	var deadline := Time.get_ticks_msec() + 25000
	_stamp("drain_%d" % target)
	while world.lab_clock().pending > 0:
		if not _check(world.lab_clock().state == "running" and Time.get_ticks_msec() < deadline,
			"A fila anterior foi processada a 1× antes da medição"):
			return
		await process_frame
	while world.thermal_statistics().regions < target:
		var count: int = world.thermal_statistics().regions
		var spot := Vector2i(2048 + (count % 4) * 32, 2048 + floori(count / 4.0) * 32)
		if not _check(world.thermal_activate(spot), "Ativação da população térmica"):
			return
	scene._terrain.refresh_thermal()
	RenderingServer.viewport_set_measure_render_time(root.get_viewport_rid(), true)
	_stamp("setup_%d" % target)
	await create_timer(0.6).timeout
	_stamp("thermal_%d" % target)
	var began := Time.get_ticks_usec()
	var first_tick: int = world.lab_clock().tick
	var prior := world.thermal_statistics()
	var frames := 0
	var ms := 0.0
	var samples := 0
	while Time.get_ticks_usec() - began < 2_300_000:
		await process_frame
		frames += 1
		if frames % 20 == 0:
			var reading := world.thermal_statistics()
			if reading.steps != prior.steps:
				ms += float(reading.ms)
				samples += 1
				prior = reading
	var elapsed := (Time.get_ticks_usec() - began) / 1_000_000.0
	var ticks_per_s := float(world.lab_clock().tick - first_tick) / elapsed
	var final := world.thermal_statistics()
	_check(samples >= 2, "Ao menos dois passos térmicos amostrados na fase de carga")
	_check(absf(ticks_per_s - 60) < 4, "Ensaio de carga em regime de 60 ticks/s")
	print("XY_THERMAL_RENDER " + JSON.stringify({"regions": target, "reservoirs": final.reservoirs,
		"fps": frames / elapsed, "ticks_per_s": ticks_per_s, "thermal_ms": ms / maxi(1, samples), "samples": samples,
		"bytes": final.region_bytes, "conducted_j": final.conducted, "residual_j": final.energy_residual, "residual_kg": final.mass_residual}))
	world.lab_control("pause")


func _verify_arrows(scene: WorldView) -> void:
	var view := ExperimentView.new()
	scene.add_child(view)
	scene.zoom_at(18.0, SITE)
	scene._camera.position = SITE
	for angle in range(0, 360, 10):
		var direction := Vector2.from_angle(deg_to_rad(angle))
		var reading := {"position": Vector3(SITE.x * 10, SITE.y * 10, 1),
			"velocity": Vector3(direction.x, direction.y, 0) * 13,
			"force": Vector3(direction.x, direction.y, 0) * 180}
		view.display([], reading, 10, 18)
		await RenderingServer.frame_post_draw
	view.queue_free()
	scene.zoom_at(8, SITE)


func _wait_world(scene: WorldView) -> void:
	var deadline := Time.get_ticks_msec() + 30000
	while scene.generation_in_progress() and Time.get_ticks_msec() < deadline:
		await process_frame


func _stamp(phase: String) -> void:
	if not _output.is_empty():
		var file := FileAccess.open(_output.path_join("game-phase.txt"), FileAccess.WRITE)
		if file != null:
			file.store_line(phase)


func _capture(name: String) -> void:
	if _output.is_empty():
		return
	await RenderingServer.frame_post_draw
	_check(root.get_texture().get_image().save_png(_output.path_join(name)) == OK, "Captura " + name)


func _check(condition: bool, caption: String) -> bool:
	if not condition:
		_failures += 1
		push_error(caption)
	return condition
