extends SceneTree

const SCENE = preload("res://scenes/universes.tscn")
var _errors := 0
var _output := ""


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_output = args[0]
	var folder := ProjectSettings.globalize_path("res://").path_join(
		"../build/chemistry-smoke/%s" % str(Time.get_unix_time_from_system()).replace(".", "-")).simplify_path()
	var menu := SCENE.instantiate()
	menu.storage_directory = folder
	root.add_child(menu)
	current_scene = menu
	_check(Engine.max_fps == 0 and Engine.physics_ticks_per_second == 60, "FPS ilimitado e 60 ticks por padrão")
	menu._settings_page()
	var cap: OptionButton = menu._screen.get_node("FrameLimit")
	_check(cap.item_count == 4 and cap.get_item_id(1) == 30 and cap.get_item_id(2) == 60 and cap.get_item_id(3) == 120,
		"Interface oferece todos os limites")
	var apply: Button
	for widget: Node in menu._screen.get_children():
		if widget is Button and widget.text == "Aplicar configurações":
			apply = widget
	cap.select(3)
	apply.pressed.emit()
	var saved_config := ConfigFile.new()
	_check(Engine.max_fps == 120 and saved_config.load(folder.path_join("renderizacao.cfg")) == OK and
		saved_config.get_value("renderizacao", "fps") == 120, "Limite de FPS aplicado e salvo")
	var world: XYWorld = menu._backend
	_check(world.create_configured_world("425729344589", Vector2i(64, 64), 32, 10.0).is_empty(), "Universo pequeno de teste")
	_check(menu._begin("initial", 0, 0, "Bancada de química", ""), "Publicação inicial")
	await _wait(menu)
	if not _check(menu._active > 0, "Mundo aberto no fluxo do menu"):
		quit(1)
		return
	var simulation_id: int = menu._active
	var lab = _show_chemistry(menu)
	_check(lab._element.item_count == 118 and lab._catalog_species.item_count == 23, "Catálogos ligados ao laboratório")
	lab._nav.select(3)
	lab._show_page(3)
	lab._show_element(7)
	_check("Oxigênio" in lab._catalog_text.text and "Intervalo" in lab._catalog_text.text, "Catálogo mostra a massa de referência")
	await _capture("elementos.png")
	lab._show_species(0)
	_check("18.015" in lab._catalog_text.text and "sólida" in lab._catalog_text.text, "Leitura da substância pela interface")

	lab._nav.select(0)
	lab._show_page(0)
	lab._create()
	var a: int = lab._a.get_selected_id()
	lab.choose_cell(Vector2i(36, 35))
	lab._locate()
	lab._unit.select(1)
	lab._amount.value = 1
	lab._add()
	lab._unit.select(0)
	lab._substance.select(lab._substance.get_item_index(13))
	lab._amount.value = .001
	lab._add()
	var original := world.chemistry_report(a)
	_check(original.region == Vector2i(1, 1) and absf(original.ph - 3.0) < 1e-8, "pH 3 e identificação do chunk")
	_check(absf(original.kg - 1.000001008) < 1e-10 and original.liquid == 1.0, "Uma única água em fase líquida")
	lab._nav.select(1)
	lab._show_page(1)
	lab.refresh()
	_check("pH ideal estimado 3.000" in lab._reading.text, "Balanço e leitura do pH chegam ao painel")
	await _capture("solucao-e-balanco.png")

	lab._substance.select(lab._substance.get_item_index(14))
	lab._amount.value = .0005
	lab._add()
	lab._reaction.select(lab._reaction.get_item_index(1))
	lab._enable(true)
	var thermal_id := world.thermal_create(10, 1, 40, 2)
	_check(thermal_id > 0 and world.chemistry_exchange(a, thermal_id, 10.0), "Troca com reservatório da aba Térmica")
	for i in 30:
		world.lab_control("step")
	lab._nav.select(2)
	lab._show_page(2)
	lab.refresh()
	for i in 30:
		world.lab_control("step")
	lab._refresh_at = 0
	lab.refresh()
	_check(lab._history.size() >= 2, "Gráfico recebeu medições nativas")
	await _capture("grafico-quimico.png")

	var report := world.chemistry_report(a)
	_check(report.extents[1] > 0 and report.extents[1] < .0005, "Neutralização progressiva no scheduler")
	_check(absf(world.chemistry_balance().energy_residual_j) < 1e-7, "Conservação de energia")
	var initial_tick: int = world.lab_clock().tick
	_check(menu._start_save("manual"), "Publicação de revisão química")
	await _wait(menu)
	var revision: Dictionary = world.storage_revisions(simulation_id).rows[0]
	_check(revision.kind == 1, "Salvamento manual publicado")
	for i in 30:
		world.lab_control("step")
	var expected := world.chemistry_report(a)
	menu._load(simulation_id, revision.id)
	await _wait(menu)
	_check(world.lab_clock().state == "paused" and world.lab_clock().tick == initial_tick, "Reabertura em pausa no tick salvo")
	_check(world.chemistry_report(a) == report, "Estoque, energia, região e reação restaurados")
	_check(_show_chemistry(menu)._a.get_selected_id() == a, "Reservatório restaurado é selecionável na interface")
	for i in 30:
		world.lab_control("step")
	_check(world.chemistry_report(a) == expected, "Continuação reproduz a execução ininterrupta")
	print("XY_SMOKE PASS" if _errors == 0 else "XY_SMOKE FAIL")
	quit(0 if _errors == 0 else 1)


func _show_chemistry(menu: Node) -> Control:
	menu._view._show_lab(true)
	menu._view._lab._tabs.current_tab = 4
	return menu._view._lab._chemistry


func _wait(menu: Node) -> void:
	var deadline := Time.get_ticks_msec() + 20000
	while not menu._job.is_empty() and Time.get_ticks_msec() < deadline:
		await process_frame
	_check(menu._job.is_empty(), "Operação assíncrona concluída")


func _capture(name: String) -> void:
	if _output.is_empty():
		return
	await create_timer(.6).timeout
	await RenderingServer.frame_post_draw
	_check(root.get_texture().get_image().save_png(_output.path_join(name)) == OK, "Captura " + name)


func _check(ok: bool, message: String) -> bool:
	if not ok:
		_errors += 1
		push_error(message)
	return ok
