extends SceneTree

const WorldView = preload("res://scripts/world_view.gd")
const WORLD_SCENE = preload("res://scenes/world.tscn")

var _failures := 0
var _perf_dir := ""


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var arguments := OS.get_cmdline_user_args()
	if not arguments.is_empty():
		_perf_dir = arguments[0]
	_check_bridge()
	var scene: WorldView = WORLD_SCENE.instantiate()
	scene.initial_seed = "425729344589"
	root.add_child(scene)
	current_scene = scene
	await _wait_world(scene)
	var info := scene._world.world_info()
	_check(info.get("size_cells") == Vector2i(4096, 4096), "Cena iniciou com a configuração padrão")
	_check(info.get("total_chunks") == 16384, "Mundo completo acessível a partir da cena")
	_check(info.get("generator_version") == 2, "A extensão usa o gerador geográfico")
	_check(info.get("strata_version") == 2 and info.get("accounted_depth_m") == 100.0,
		"A coluna padrão tem versão própria e contabiliza 100 m")
	_check(info.get("strata_bytes") == 33554432 + 65 * 65 * 8, "Cobertura e malha regional")
	_check(info.get("estimated_terrain_bytes") > 67108864 and info.get("estimated_terrain_bytes") < 268435456,
		"Camadas persistentes respeitam o orçamento")
	_check(scene._terrain.rendered_chunks() == 0, "Visão geral começa com a textura reduzida")
	_stamp("initial")
	await process_frame
	if not _perf_dir.is_empty():
		await create_timer(1.25).timeout
		await _capture("visao-geral.png")
		await _measure_view(scene, "overview", Vector2.ZERO)

	var wheel := InputEventMouseButton.new()
	wheel.button_index = MOUSE_BUTTON_WHEEL_UP
	wheel.pressed = true
	wheel.position = root.get_visible_rect().get_center()
	# The dummy 64 × 64 viewport has its centre inside the HUD.
	if scene.get_node("HUD/Panel").get_global_rect().has_point(wheel.position):
		wheel.position = Vector2(12, 12)
	wheel.global_position = wheel.position
	var fit_zoom := scene._camera.zoom.x
	root.push_input(wheel)
	_check(scene._camera.zoom.x > fit_zoom, "Rolagem movimenta o zoom pela entrada do Godot")
	scene.reset_camera()

	var center: Vector2 = scene._camera.position
	var landmark := Vector2i(center + Vector2(32, 16))
	var saved := scene._world.inspect_cell(landmark)
	var saved_matter := scene._world.inspect_matter(landmark)
	var viewport := root.get_visible_rect().size
	var intermediate_zoom := maxf(viewport.x, viewport.y) / 600.0
	scene.zoom_at(intermediate_zoom, center)
	for frame in 14:
		await process_frame
	_check(scene._terrain.detail_level() == 4, "Visualização intermediária usa mosaicos agrupados")
	if not _perf_dir.is_empty():
		await _capture("intermediario.png")
		await _measure_view(scene, "intermediate", Vector2.ZERO)
	scene.reset_camera()
	scene.zoom_at(8.0, center)
	_check(is_equal_approx(scene._camera.zoom.x, 8.0), "Zoom aplicado")
	scene.pan_by(Vector2(32, 16))
	_check(scene._camera.position == center + Vector2(32, 16), "Câmera se desloca")
	scene.select_at(scene._camera.position)
	_check(scene._clicked_cell == Vector2i(scene._camera.position), "Célula selecionada")
	for frame in 14:
		await process_frame
	_check(scene._terrain.rendered_chunks() > 0, "Chunks visíveis foram desenhados")
	_check(scene._terrain.rendered_chunks() <= 96, "Cota de texturas respeitada")
	_check(scene._world.inspect_cell(landmark) == saved, "A câmera e o zoom preservam os dados")
	_check(scene._world.inspect_matter(landmark) == saved_matter, "A câmera e o zoom preservam a matéria")
	if not _perf_dir.is_empty():
		await _capture("detalhe.png")
	for mode in range(1, 15):
		scene._change_mode(mode)
		await process_frame
		_check(scene._world.inspect_cell(landmark) == saved, "Trocar o mapa preserva os dados")
		_check(scene._world.inspect_matter(landmark) == saved_matter, "Trocar o mapa preserva a coluna")
		if mode == 8 and not _perf_dir.is_empty():
			await _capture("drenagem.png")
		if mode == 10 and not _perf_dir.is_empty():
			for frame in 12:
				await process_frame
			await _capture("espessura.png")
		if mode == 14 and not _perf_dir.is_empty():
			for frame in 12:
				await process_frame
			await _capture("volume-agua.png")
	scene._change_mode(0)
	_check_matter_panel(scene, landmark)
	if not _perf_dir.is_empty():
		for frame in 12:
			await process_frame
		await _capture("coluna.png")
	var totals_tab: Button = scene.get_node("%TotalsTab")
	totals_tab.pressed.emit()
	_check(scene._matter_stats_body.visible and scene._matter_stats_body.text.contains("Massa total contabilizada"),
		"Inventário mundial apresentado na aba")
	if not _perf_dir.is_empty():
		await _capture("inventario.png")
	scene._show_detail(false, 0)
	scene.zoom_at(18.0, scene._camera.position)
	if not _perf_dir.is_empty():
		await _measure_view(scene, "max_zoom", Vector2.ZERO)
		scene.pan_by(Vector2(-1200, -600))
		await _measure_view(scene, "fast_pan", Vector2(9, 4))

	scene.pan_by(Vector2(1.0e6, -1.0e6))
	var half := root.get_visible_rect().size / scene._camera.zoom * 0.5
	_check(scene._camera.position.is_equal_approx(Vector2(4096 - half.x, half.y)), "Câmera para nas fronteiras")
	scene.reset_camera()
	await process_frame
	_check(scene._terrain.rendered_chunks() == 0, "Visão geral libera texturas detalhadas")

	var seeds := ["17"] if _perf_dir.is_empty() else ["17", "2026", "18446744073709551615"]
	for pass_index in seeds.size():
		var seed: String = seeds[pass_index]
		var previous: String = scene._world.world_info().seed
		_stamp("regenerating_%d" % (pass_index + 1))
		scene._seed_input.text = seed
		var generate: Button = scene.get_node("%Generate")
		generate.pressed.emit()
		_check(scene.generation_in_progress(), "A interface iniciou a geração em segundo plano")
		_check(scene._world.world_info().seed == previous, "O mundo anterior permanece durante a geração")
		await _wait_world(scene)
		info = scene._world.world_info()
		_check(info.seed == seed, "Botão de regeneração aplicou a seed decimal")
		print("XY_GENERATION ", JSON.stringify({"seed": seed, "ms": info.generation_ms}))
		_stamp("steady_%d" % (pass_index + 1))
		if not _perf_dir.is_empty():
			await create_timer(0.65).timeout
			if pass_index == 0:
				await _capture("seed-17.png")
	_check(not scene.regenerate("18446744073709551616"), "Entrada fora de uint64 é recusada")
	_check(scene._world.world_info().seed == info.seed, "Regeneração inválida preserva o mundo")
	scene.queue_free()
	await process_frame
	print("XY_SMOKE ", "PASS" if _failures == 0 else "FAIL %d" % _failures)
	quit(0 if _failures == 0 else 1)


func _check_bridge() -> void:
	_check(ClassDB.class_exists(&"XYWorld"), "GDExtension registrou XYWorld")
	var bridge := XYWorld.new()
	var maximum_seed := "18446744073709551615"
	_check(bridge.create_configured_world(maximum_seed, Vector2i(35, 19), 16, 10.0).is_empty(), "Criou mundo de teste")
	_check(bridge.world_info().get("seed") == maximum_seed, "Seed uint64 atravessa a extensão sem perda")
	var tile := bridge.chunk_data(Vector2i(2, 1))
	_check(tile.get("origin") == Vector2i(32, 16) and tile.get("size") == Vector2i(3, 3), "Chunk parcial")
	if not tile.is_empty():
		_check(tile.altitudes.size() == 9, "Copiou apenas as nove células do chunk")
		_check(tile.altitudes[8] == bridge.altitude_at(Vector2i(34, 18)), "Chunk e consulta isolada concordam")
	_check(bridge.altitude_at(Vector2i(35, 18)) == null, "Coordenada exclusiva na fronteira")
	_check(bridge.chunk_data(Vector2i(3, 0)).is_empty(), "Chunk inválido não retorna dados")
	_check(bridge.overview(Vector2i(8, 6)).size() == 48, "Visão geral tem resolução independente")
	for mode in 15:
		_check(bridge.map_pixels(Vector2i.ZERO, Vector2i(35, 19), Vector2i(8, 6), mode).size() == 192,
			"Mapa %d retorna todas as amostras RGBA" % mode)
	_check(bridge.map_pixels(Vector2i(40, 0), Vector2i(3, 3), Vector2i(2, 2), 0).is_empty(),
		"Textura fora dos limites é recusada")
	_check(bridge.inspect_cell(Vector2i(34, 18)).chunk == Vector2i(2, 1), "Coordenadas do inspetor")
	_check(bridge.inspect_matter(Vector2i(-1, 0)).is_empty(), "Coluna inexistente fora do mundo")
	var granite := bridge.material_properties(1)
	_check(granite.material == "Granito" and granite.porosity.value > 0.0 and granite.hardness.value == null,
		"Catálogo distingue propriedades numéricas e ausentes")
	var water := bridge.material_properties(10)
	_check(water.state == "liquid" and water.porosity.status == "not_applicable",
		"Porosidade de água marcada como não aplicável")
	_check(bridge.material_properties(256).is_empty(), "Identificador inválido recusado sem truncamento")
	_check(bridge.create_configured_world("17", Vector2i(32, 32), 16, 10.0, 12.5).is_empty(),
		"Profundidade configurável na extensão")
	var column := bridge.inspect_matter(Vector2i(5, 5))
	var surface := bridge.inspect_cell(Vector2i(5, 5))
	_check(is_equal_approx(column.accounted_depth_m, 12.5) and is_equal_approx(column.solids.bulk_m3, 1250.0),
		"Comprimento contabilizado convertido em volume")
	_check(is_equal_approx(column.water.volume_m3, surface.depth * 100.0),
		"Água superficial preserva a profundidade da hidrografia")
	_check(bridge.world_matter_statistics().materials.size() == 11, "Inventário por material abrange o catálogo")
	_check(bridge.create_configured_world(maximum_seed, Vector2i(35, 19), 16, 10.0).is_empty(),
		"Recarregou o mundo de teste padrão")
	_check(not bridge.create_configured_world("2", Vector2i(0, 10), 16, 10.0).is_empty(), "Dimensões inválidas")
	_check(bridge.world_info().get("seed") == maximum_seed, "Configuração inválida preserva estado")


func _check_matter_panel(scene: WorldView, landmark: Vector2i) -> void:
	var picked := landmark
	for offset in [Vector2i(6, 0), Vector2i(7, 0), Vector2i(8, 0), Vector2i(6, 1), Vector2i(5, 2)]:
		var candidate: Vector2i = landmark + offset
		if scene._world.inspect_cell(candidate).wet:
			picked = candidate
			break
	scene.select_at(Vector2(picked) + Vector2(0.5, 0.5))
	var button: Button = scene.get_node("%MatterButton")
	button.button_pressed = true
	var diagram: Control = scene.get_node("%ColumnView")
	_check(scene._matter_cell_body.visible and scene._matter_cell_body.text.contains("Massa total contabilizada"),
		"O painel exibe as quantidades da coluna escolhida")
	_check(diagram.visible, "O diagrama da coluna está visível")


func _wait_world(scene: WorldView) -> void:
	var deadline := Time.get_ticks_msec() + 45000
	while scene.generation_in_progress() and Time.get_ticks_msec() < deadline:
		await process_frame
	_check(not scene.generation_in_progress(), "A geração terminou dentro do prazo")


func _measure_view(scene: WorldView, phase: String, step: Vector2) -> void:
	_stamp(phase)
	for warmup in 12:
		await process_frame
	var begin := Time.get_ticks_usec()
	var longest_us := 0
	var previous := begin
	const FRAMES := 240
	for frame in FRAMES:
		if step != Vector2.ZERO:
			scene.pan_by(step)
		await process_frame
		var now := Time.get_ticks_usec()
		longest_us = maxi(longest_us, now - previous)
		previous = now
	var elapsed := (previous - begin) / 1000000.0
	print("XY_RENDER ", JSON.stringify({
		"phase": phase,
		"frames": FRAMES,
		"elapsed_s": elapsed,
		"mean_fps": FRAMES / elapsed,
		"longest_frame_ms": longest_us / 1000.0,
		"visible_tiles_last": scene._terrain.rendered_tiles()
	}))


func _capture(name: String) -> void:
	await RenderingServer.frame_post_draw
	var image := root.get_texture().get_image()
	_check(image != null and not image.is_empty(), "Captura do viewport disponível")
	if image != null and not image.is_empty():
		_check(image.save_png(_perf_dir.path_join(name)) == OK, "Salvou " + name)


func _stamp(phase: String) -> void:
	if _perf_dir.is_empty():
		return
	var marker := FileAccess.open(_perf_dir.path_join("game-phase.txt"), FileAccess.WRITE)
	if marker != null:
		marker.store_string(phase)


func _check(condition: bool, message: String) -> void:
	if not condition:
		push_error("XY: " + message)
		_failures += 1
