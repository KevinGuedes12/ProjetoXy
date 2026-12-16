extends SceneTree

const WorldView = preload("res://scripts/world_view.gd")
const SCENE = preload("res://scenes/world.tscn")
var errors := 0
var output := ""


func _initialize() -> void:
	call_deferred("_run")


func _check(ok: bool, what: String) -> void:
	if not ok:
		errors += 1
		push_error("XY: " + what)


func _button(which: MouseButton, point: Vector2, pressed := true) -> void:
	var event := InputEventMouseButton.new()
	event.position = point
	event.global_position = point
	event.button_index = which
	event.pressed = pressed
	event.button_mask = MOUSE_BUTTON_MASK_MIDDLE if pressed and which == MOUSE_BUTTON_MIDDLE else 0
	root.push_input(event)


func _motion(point: Vector2, movement: Vector2) -> void:
	var event := InputEventMouseMotion.new()
	event.position = point
	event.global_position = point
	event.relative = movement
	event.button_mask = MOUSE_BUTTON_MASK_MIDDLE
	root.push_input(event)


func _capture(file: String) -> void:
	if output.is_empty():
		return
	for i in 12:
		await process_frame
	await RenderingServer.frame_post_draw
	_check(root.get_texture().get_image().save_png(output.path_join(file + ".png")) == OK, "Captura " + file)


func _run() -> void:
	if not OS.get_cmdline_user_args().is_empty():
		output = OS.get_cmdline_user_args()[0]
	if root.get_visible_rect().size.x<500: root.size=Vector2i(1152,768)
	var scene: WorldView = SCENE.instantiate()
	scene.managed_mode = true
	root.add_child(scene)
	current_scene = scene
	var world := scene._world
	var side := 512 if output.is_empty() else 4096
	_check(world.create_configured_world("425729344589", Vector2i(side, side), 32, 10.0).is_empty(), "Geração")
	scene._publish_world()
	await process_frame
	await process_frame
	var center := Vector2.ONE * (side * 0.5)
	var dummy := root.get_visible_rect().size.x < 500
	var point := Vector2(10, 10) if dummy else Vector2(720, 330)
	var panel := scene.dock.get_global_rect().get_center()
	var start := world.solar_info()
	_check(start.local_s == 43200 and start.year == 1 and start.ordinal == 1, "Época")
	_check(not world.solar_configure(91, 0), "Latitude inválida")
	scene.zoom_at(8, center)
	var anchor := scene.get_canvas_transform().affine_inverse() * point
	_button(MOUSE_BUTTON_WHEEL_UP, point)
	_check(is_equal_approx(scene._camera.zoom.x, 10.4) and anchor.is_equal_approx(scene.get_canvas_transform().affine_inverse() * point), "Âncora da roda")
	_button(MOUSE_BUTTON_WHEEL_DOWN, point)
	var before := scene._camera.position
	_button(MOUSE_BUTTON_MIDDLE, point)
	_motion(point, Vector2(16, 8))
	_button(MOUSE_BUTTON_MIDDLE, point, false)
	_check(scene._camera.position.is_equal_approx(before - Vector2(2,1)), "Arraste central / zoom")
	_button(MOUSE_BUTTON_LEFT, point)
	_button(MOUSE_BUTTON_LEFT, point, false)
	var clicked := scene._clicked_cell
	_check(clicked.x >= 0, "Inspeção")
	before = scene._camera.position
	_button(MOUSE_BUTTON_WHEEL_UP, panel)
	_button(MOUSE_BUTTON_WHEEL_UP, panel, false)
	_button(MOUSE_BUTTON_MIDDLE, panel)
	_motion(point, Vector2(16, 8))
	_button(MOUSE_BUTTON_MIDDLE, point, false)
	_check(scene._camera.position == before and is_equal_approx(scene._camera.zoom.x, 8), "Painel protege navegação")
	for frames: int in [30, 60, 120]:
		scene._camera.position = center
		_button(MOUSE_BUTTON_MIDDLE, point)
		for i in frames:
			_motion(point, Vector2(240.0 / frames, 0))
		_button(MOUSE_BUTTON_MIDDLE, point, false)
		print("XY_CAMERA ", frames, " ",scene._camera.position," expected ",center - Vector2(30,0))
		_check(scene._camera.position.is_equal_approx(center - Vector2(30,0)), "Deslocamento independente de FPS")
	_check(scene._clicked_cell == clicked and world.solar_info() == start, "Câmera isolada")
	scene.reset_camera()
	scene._terrain._selection.hide()
	scene._clicked_cell = Vector2i(-1,-1)
	scene._inspector.text = "Clique no terreno para inspecionar uma célula."
	scene._update_thermal_cell()
	_check(world.solar_configure(-23.5, 0), "Configurar meia-noite")
	scene._update_sun()
	_check(world.solar_info().irradiance == 0, "Noite")
	await _capture("noite")
	scene.get_node("%Night").button_pressed = false
	_check(world.solar_info().irradiance == 0, "Iluminação isolada")
	scene.get_node("%Night").button_pressed = true
	_check(world.solar_configure(-23.5, 43200), "Configurar meio-dia")
	scene._update_sun()
	await _capture("dia")
	var site := Vector2i(center + Vector2(1,1))
	_check(not world.solar_cell(site).active, "Inativo")
	scene.select_at(Vector2(site))
	scene.get_node("%SolarLab").pressed.emit()
	var lab := scene._lab._solar
	_check(scene._lab.visible and scene._lab._tabs.current_tab == 5, "Acesso ao laboratório solar")
	lab._activate()
	_check(world.solar_cell(site).active, "Ativação")
	for i in 65:
		world.lab_control("step")
	_check(world.solar_info().absorbed_j > 0 and world.solar_info().emitted_j > 0, "Radiação efetiva")
	_check(not world.solar_configure(0, 3600), "Época fixa após início")
	var snapshot := world.solar_info()
	var tick: int = world.lab_clock().tick
	lab._show_page(1)
	lab._experiment_lat.value = 85
	lab._day.value = 92
	_check(lab._preview.text.contains("Dia polar"), "Prévia polar")
	lab._experiment_lat.value = -23.5
	lab._day.value = 1
	lab._show_page(3)
	_check(lab._curves.size() == 2 and lab._curves[0].size() == 145, "Série diária")
	for index in 6:
		lab._draw_plot(index)
		await process_frame
	lab._draw_plot(1)
	scene._update_sun()
	scene._update_thermal_cell()
	await _capture("laboratorio")
	lab._span.select(1)
	lab._compare()
	_check(lab._curves.size() == 2 and lab._curves[0].size() == 367, "Série anual")
	_check(world.lab_clock().tick == tick and world.solar_info() == snapshot, "Prévia isolada")
	await _capture("ano")
	scene._show_lab(false)
	for index: int in [20,21,22,23,16]:
		scene._change_mode(index)
		_check(scene._terrain._thermal_tiles.size() == 1, "Mapa regional")
		if index in [20,21]:
			scene.zoom_at(0.6, center)
			await _capture("incidente" if index == 20 else "absorvida")
	_check(world.solar_info() == snapshot, "Mapas não alteram os balanços")
	print("XY_SMOKE ", "PASS" if errors == 0 else "FAIL %d" % errors)
	quit(0 if errors == 0 else 1)
