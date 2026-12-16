extends SceneTree

const Menu = preload("res://scripts/universe_menu.gd")
const SCENE = preload("res://scenes/universes.tscn")
var _output := ""
var _errors := 0


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_output = args[0]
	var base := ProjectSettings.globalize_path("res://").path_join("../build/persistence-smoke").simplify_path()
	var folder := base.path_join(str(Time.get_unix_time_from_system()).replace(".", "-"))
	var menu: Menu = SCENE.instantiate()
	menu.storage_directory = folder
	root.add_child(menu)
	current_scene = menu
	if not _check(menu._opened and menu._backend.world_info().is_empty(), "Menu inicia sem gerar universo"):
		quit(1)
		return
	var catalog := menu._backend.storage_catalog()
	_check(catalog.worlds.is_empty() and catalog.last_world == 0 and catalog.sqlite != "" and catalog.zstd != "",
		"Banco novo e bibliotecas ligadas")
	await _capture("menu-inicial.png")
	await _creation(menu)
	if menu._active == 0:
		quit(1)
		return
	var id := menu._active
	var world: XYWorld = menu._backend
	var seed := "18446744073709551615"
	_check(world.world_info().seed == seed, "Seed máxima preservada")
	var point := Vector2i(2049, 2049)
	var terrain := world.inspect_cell(point)
	var body := world.lab_spawn(1, 10.0, Vector2(20495, 20495), 40.0, Vector3(1, 0, 0), 0.1)
	var ice := world.thermal_create(10, 1.0, 0.0, 1)
	_check(body > 0 and ice > 0 and world.thermal_heat(ice, 166750, false), "O mundo contém estado mecânico e térmico")
	_check(world.thermal_activate(point), "Região ativa para persistir")
	_check(world.lab_control("step"), "Tick manual antes do save")
	_check(world.thermal_heat(ice, 500, true), "Fonte térmica pendente")
	var initial_tick: int = world.lab_clock().tick
	var initial_body := world.lab_body(body)
	_stamp("manual")
	var start := Time.get_ticks_usec()
	_check(menu._start_save("manual"), "Início do salvamento manual")
	await _wait(menu)
	var saved := _top(world, id)
	_check(saved.get("kind") == 1 and saved.get("bytes", 0) > 0, "Revisão manual publicada")
	print("XY_MANUAL " + JSON.stringify({"seconds": (Time.get_ticks_usec() - start) / 1e6,
		"compressed": saved.get("bytes"), "raw": saved.get("raw_bytes"), "codec_ms": saved.get("codec_ms"),
		"write_ms": saved.get("io_ms"), "verify_ms": saved.get("verify_ms")}))
	var manual: int = saved.get("id", 0)

	_stamp("before_autosave")
	_check(world.storage_settings(true, 2, 3, 3).is_empty(), "Autosave configurável")
	_check(world.lab_control("resume"), "Simulação retomada durante o autosave")
	var frames := 0
	var work_start := 0
	var work_frames := 0
	var work_tick := 0
	var baseline_fps := 0.0
	start = Time.get_ticks_usec()
	while Time.get_ticks_usec() - start < 25_000_000:
		await process_frame
		frames += 1
		if menu._job == "automatic":
			if work_start == 0:
				work_start = Time.get_ticks_usec()
				work_tick = int(world.lab_clock().tick)
				baseline_fps = frames * 1e6 / maxi(1, work_start - start)
				_stamp("autosave")
			work_frames += 1
		if menu._job.is_empty() and frames % 10 == 0 and _top(world, id).get("kind") == 2:
			break
	var elapsed := (Time.get_ticks_usec() - start) / 1e6
	var work_elapsed := (Time.get_ticks_usec() - work_start) / 1e6
	var automatic := _top(world, id)
	_check(work_start > 0 and automatic.get("kind") == 2 and world.lab_clock().tick > initial_tick,
		"Autosave avançou com a simulação ativa")
	print("XY_AUTOSAVE " + JSON.stringify({"elapsed": elapsed, "baseline_fps": baseline_fps,
		"save_seconds": work_elapsed, "fps_during_save": work_frames / work_elapsed,
		"ticks_per_s_during_save": (world.lab_clock().tick - work_tick) / work_elapsed, "compressed": automatic.get("bytes")}))
	world.storage_settings(false, 300, 3, 3)
	await _wait(menu)

	_stamp("recovery")
	menu._finish_leave("menu")
	_check(menu._active == 0 and menu._backend.storage_catalog().last_world == id, "Menu lista o último universo")
	await _capture("universos-salvos.png")
	var saves := folder.path_join("worlds/%d/saves" % id)
	var damaged := ""
	for file: String in DirAccess.get_files_at(saves):
		if file.begins_with(str(automatic.get("number", -1)) + "-") and file.ends_with(".xyworld"):
			damaged = saves.path_join(file)
			break
	var stream := FileAccess.open(damaged, FileAccess.READ_WRITE) if not damaged.is_empty() else null
	if not _check(stream != null, "Arquivo automático de teste está acessível"):
		quit(1)
		return
	stream.seek(30000)
	var byte := stream.get_8()
	stream.seek(30000)
	stream.store_8(byte ^ 85)
	stream.flush()
	stream.close()
	menu._load(id, 0)
	await _wait(menu)
	_check(menu._active == 0 and _top(world, id).get("status") == "failed",
		"Revisão corrompida é recusada e a interface oferece recuperação")
	await _capture("revisoes-e-backups.png")
	_stamp("load")
	start = Time.get_ticks_usec()
	menu._load(id, manual)
	await _wait(menu)
	_check(menu._active == id and world.lab_clock().state == "paused" and world.lab_clock().tick == initial_tick,
		"A revisão selecionada restaura o tick e fica pausada")
	_check(world.lab_body(body) == initial_body and world.inspect_cell(point) == terrain, "Corpo e terreno restaurados")
	var mix: Dictionary = world.thermal_report(ice, 0).get("a", {})
	_check(mix.get("solid") == 0.5 and mix.get("liquid") == 0.5 and mix.get("power") == 500,
		"Meia fusão e fonte térmica restauradas")
	_check(world.thermal_cell(point).active, "Região térmica restaurada")
	_check(menu._view._lab._thermal._a == ice, "Reservatório restaurado aparece no laboratório")
	print("XY_LOAD " + JSON.stringify({"seconds": (Time.get_ticks_usec() - start) / 1e6,
		"resumed_tick": world.lab_clock().tick}))
	_capture_finish()


func _creation(menu: Menu) -> void:
	_stamp("initial")
	var start := Time.get_ticks_usec()
	menu._start_new("Universo Boreal", "Ensaio de persistência com seed de 64 bits.", "18446744073709551615")
	await _wait(menu)
	if not _check(menu._active > 0, "Criação termina somente após publicar a revisão inicial"):
		return
	var r := _top(menu._backend, menu._active)
	print("XY_INITIAL " + JSON.stringify({"seconds": (Time.get_ticks_usec() - start) / 1e6,
		"generation_ms": menu._backend.world_info().generation_ms, "kind": r.get("kind"),
		"compressed": r.get("bytes"), "raw": r.get("raw_bytes")}))


func _top(world: XYWorld, id: int) -> Dictionary:
	var rows: Array = world.storage_revisions(id).get("rows", [])
	return rows.front() if not rows.is_empty() else {}


func _wait(menu: Menu) -> void:
	var expires := Time.get_ticks_msec() + 45000
	while not menu._job.is_empty() and Time.get_ticks_msec() < expires:
		await process_frame
	_check(menu._job.is_empty(), "Operação assíncrona concluída")


func _capture(name: String) -> void:
	if _output.is_empty():
		return
	await RenderingServer.frame_post_draw
	_check(root.get_texture().get_image().save_png(_output.path_join(name)) == OK, "Captura " + name)


func _capture_finish() -> void:
	if _errors == 0:
		print("XY_SMOKE PASS")
	quit(0 if _errors == 0 else 1)


func _stamp(phase: String) -> void:
	if _output.is_empty():
		return
	var marker := FileAccess.open(_output.path_join("game-phase.txt"), FileAccess.WRITE)
	if marker != null:
		marker.store_line(phase)


func _check(condition: bool, caption: String) -> bool:
	if not condition:
		_errors += 1
		push_error(caption)
	return condition
