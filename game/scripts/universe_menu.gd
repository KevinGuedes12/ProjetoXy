extends Node

const WORLD_SCENE = preload("res://scenes/world.tscn")
const WorldView = preload("res://scripts/world_view.gd")
const INTEGRITY := {"valid": "Verificada", "failed": "Leitura falhou", "incompatible": "Incompatível"}
const KINDS := ["Inicial", "Manual", "Automático", "Backup"]
const FRAME_LIMITS := [0, 30, 60, 120]
@export var storage_directory := ""

var _backend := XYWorld.new()
var _view: WorldView
var _layer := CanvasLayer.new()
var _menu := PanelContainer.new()
var _screen: VBoxContainer
var _sidebar: VBoxContainer
var _caption: Label
var _notice := Label.new()
var _progress := ProgressBar.new()
var _banner := Label.new()
var _catalog := {}
var _selected := {}
var _directory := ""
var _job := ""
var _after_save := ""
var _pending_name := ""
var _pending_description := ""
var _active := 0
var _requested_world := 0
var _was_running := false
var _opened := false
var _auto_elapsed := 0.0
var _notice_s := 0.0
var _close_dialog: ConfirmationDialog
var _world_details: Label
var _world_preview: TextureRect


func _ready() -> void:
	get_tree().auto_accept_quit = false
	_layer.layer = 20
	add_child(_layer)
	_setup_ui()
	_directory = ProjectSettings.globalize_path("user://universos")
	if not storage_directory.is_empty():
		_directory = storage_directory
	var args := OS.get_cmdline_user_args()
	var i := args.find("--storage-dir")
	if i >= 0 and i + 1 < args.size():
		_directory = args[i + 1]
	var settings := ConfigFile.new()
	settings.load(_directory.path_join("renderizacao.cfg"))
	var cap := int(settings.get_value("renderizacao", "fps", 0))
	if Engine.max_fps == 0 and not "--max-fps" in OS.get_cmdline_args():
		Engine.max_fps = cap if cap in FRAME_LIMITS else 0
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var error := _backend.storage_open(_directory)
	_opened = error.is_empty()
	_backend.enable_history(_opened and storage_directory.is_empty() and i<0 and not "--benchmark" in args and not "--script" in OS.get_cmdline_args())
	_reload()
	_home()
	if not error.is_empty():
		_message(error)


func _setup_ui() -> void:
	var theme := Theme.new()
	theme.default_font_size = 17
	_menu.theme = theme
	_menu.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var background := StyleBoxFlat.new()
	background.bg_color = Color("#131d1e")
	_menu.add_theme_stylebox_override("panel", background)
	_layer.add_child(_menu)
	var margin := MarginContainer.new()
	for side: String in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, 32)
	_menu.add_child(margin)
	var layout := HBoxContainer.new()
	layout.add_theme_constant_override("separation", 28)
	margin.add_child(layout)
	_sidebar = VBoxContainer.new()
	_sidebar.custom_minimum_size.x = 222
	_sidebar.add_theme_constant_override("separation", 12)
	layout.add_child(_sidebar)
	var content := PanelContainer.new()
	content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var panel := StyleBoxFlat.new()
	panel.bg_color = Color("#1b2828")
	panel.border_color = Color("#344844")
	panel.set_border_width_all(1)
	panel.set_corner_radius_all(8)
	content.add_theme_stylebox_override("panel", panel)
	layout.add_child(content)
	var inset := MarginContainer.new()
	for side: String in ["left", "right", "top", "bottom"]:
		inset.add_theme_constant_override("margin_" + side, 22)
	content.add_child(inset)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 12)
	inset.add_child(column)
	_caption = _label(column, "", 25)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	column.add_child(scroll)
	_screen = VBoxContainer.new()
	_screen.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_screen.add_theme_constant_override("separation", 12)
	scroll.add_child(_screen)
	_notice.modulate = Color("#ffce8a")
	_notice.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_notice.hide()
	column.add_child(_notice)
	_progress.max_value = 100
	_progress.hide()
	column.add_child(_progress)
	_banner.position = Vector2(438, 12)
	_banner.add_theme_color_override("font_shadow_color", Color("#131d1e"))
	_banner.add_theme_constant_override("shadow_offset_x", 2)
	_banner.add_theme_constant_override("shadow_offset_y", 2)
	_banner.hide()
	_layer.add_child(_banner)


func _reload() -> void:
	_catalog = _backend.storage_catalog() if _opened else {}
	if _catalog.has("error"):
		_message(_catalog.error)
	if not _selected.is_empty():
		_selected = _find_world(_selected.id)


func _find_world(id: int) -> Dictionary:
	for entry: Dictionary in _catalog.get("worlds", []):
		if entry.id == id:
			return entry
	return {}


func _sidebar_buttons(in_world: bool) -> void:
	_clear(_sidebar)
	_label(_sidebar, "Projeto XY", 35)
	_sidebar.add_child(HSeparator.new())
	if in_world:
		_button(_sidebar, "Continuar", _resume)
		_button(_sidebar, "Salvar", _start_save.bind("manual"))
		_button(_sidebar, "Salvar como…", _save_as_page)
		_button(_sidebar, "Criar backup", _start_save.bind("backup"))
		_button(_sidebar, "Salvar e voltar ao menu inicial", _save_then.bind("menu"))
		_button(_sidebar, "Salvar e sair", _save_then.bind("exit"))
		_button(_sidebar, "Voltar ao menu", _leave.bind("menu"))
		_button(_sidebar, "Sair sem salvar…", _discard)
	else:
		var previous: Dictionary = _find_world(int(_catalog.get("last_world", 0)))
		_button(_sidebar, "Continuar universo", _load.bind(int(previous.get("id", 0)), 0)).disabled = previous.is_empty()
		_button(_sidebar, "Criar novo universo", _create_page).disabled = not _opened
		_button(_sidebar, "Carregar universo", _world_list).disabled = not _opened
	_button(_sidebar, "Configurações", _settings_page).disabled = not _opened
	if not in_world: _button(_sidebar, "Sair", _leave.bind("exit"))


func _home() -> void:
	_menu.show()
	_sidebar_buttons(false)
	_world_list()


func _page(title: String) -> void:
	_sidebar.show()
	_caption.show()
	_caption.text = title
	_clear(_screen)


func _world_list() -> void:
	_page("Universos")
	var worlds: Array = _catalog.get("worlds", [])
	if worlds.is_empty():
		_label(_screen, "Crie um universo para começar. Ele aparecerá aqui após o primeiro salvamento.")
		_button(_screen, "Criar novo universo", _create_page).disabled = not _opened
		return
	var split := HBoxContainer.new()
	split.add_theme_constant_override("separation", 18)
	_screen.add_child(split)
	var rows := ItemList.new()
	rows.custom_minimum_size = Vector2(248, 303)
	split.add_child(rows)
	var details := VBoxContainer.new()
	details.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	split.add_child(details)
	_world_preview = TextureRect.new()
	_world_preview.custom_minimum_size = Vector2(176, 137)
	_world_preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_world_preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_world_preview.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
	details.add_child(_world_preview)
	_world_details = _label(details, "")
	var index := 0
	for i in worlds.size():
		rows.add_item(worlds[i].name)
		if worlds[i].id == int(_selected.get("id", -1)):
			index = i
	rows.item_selected.connect(func(row: int) -> void: _choose(worlds[row]))
	rows.item_activated.connect(func(row: int) -> void: _load(worlds[row].id, 0))
	rows.select(index)
	_choose(worlds[index])
	var actions := HFlowContainer.new()
	_screen.add_child(actions)
	_button(actions, "Carregar", func() -> void: _load(_selected.id, 0))
	_button(actions, "Revisões e backups", _revision_page)
	_button(actions, "Editar", _edit_page)
	_button(actions, "Duplicar", _duplicate_page)
	_button(actions, "Excluir da lista", _archive_selected)


func _choose(world: Dictionary) -> void:
	_selected = world
	_world_preview.texture = null
	if not world.thumbnail.is_empty() and FileAccess.file_exists(world.thumbnail):
		var picture := Image.new()
		if picture.load(world.thumbnail) == OK:
			_world_preview.texture = ImageTexture.create_from_image(picture)
	_world_details.text = ("%s\n%s\nSeed %s\nCriado %s\nÚltima execução %s\n"
		+ "%.2f s simulados · %.2f MiB ocupados · formato %d\nIntegridade · %s") % [
		world.name, world.description, world.seed, _local_date(world.created), _local_date(world.played),
		world.seconds, world.bytes / 1048576.0, world.version, INTEGRITY.get(world.integrity, world.integrity)]


func _create_page() -> void:
	_page("Criar novo universo")
	_sidebar.hide()
	_caption.hide()
	_message("")
	var form:=preload("res://scripts/world_creation.gd").new()
	_screen.add_child(form)
	form.setup(self)


func _start_new(world_name: String, description: String, seed: String, dimensions:=Vector2i.ZERO, depth:=100.0, base:=60) -> void:
	if not _opened or not _job.is_empty():
		return
	if world_name.strip_edges().is_empty() or world_name.to_utf8_buffer().size() > 320 or description.to_utf8_buffer().size() > 4096:
		_message("Informe um nome e uma descrição dentro dos limites.")
		return
	if dimensions==Vector2i.ZERO: dimensions=_backend.creation_limits().default_size
	var error := _backend.start_configured(seed,dimensions,depth,base,world_name.strip_edges())
	if not error.is_empty():
		_message(error)
		return
	_pending_name = world_name.strip_edges()
	_pending_description = description
	_job = "generation"
	_message("Gerando o terreno…", true)
	_progress.show()


func _thumbnail() -> PackedByteArray:
	var info := _backend.world_info()
	var size := Vector2i(192, 128)
	var pixels := _backend.map_pixels(Vector2i.ZERO, info.size_cells, size, 1)
	if pixels.size() != size.x * size.y * 4:
		return PackedByteArray()
	# Use the same elevation layer and palette as the geographic altitude view.
	var image := Image.create_empty(size.x, size.y, false, Image.FORMAT_RGB8)
	for y in size.y:
		for x in size.x:
			var index := (y * size.x + x) * 4
			var value := pixels[index] / 255.0
			var color: Color
			if value < 0.5:
				color = Color("#1f3b66").lerp(Color("#5ea6ba"), value * 2.0)
			else:
				var elevation := (value - 0.5) * 2.0
				color = Color("#b08759").lerp(Color("#a15c47"), smoothstep(0.0, 0.6, elevation))
				color = color.lerp(Color("#fcf0d1"), smoothstep(0.42, 0.98, elevation))
			image.set_pixel(x, y, color)
	return image.save_png_to_buffer()


func _load(id: int, revision: int) -> void:
	if id <= 0 or not _job.is_empty():
		return
	_requested_world = id
	_begin("load", id, revision)


func _begin(op: String, id: int, revision := 0, name := "", description := "", thumbnail := PackedByteArray()) -> bool:
	if not _job.is_empty():
		return false
	var error := _backend.storage_begin(op, id, revision, name, description, thumbnail)
	if not error.is_empty():
		_message(error)
		return false
	_job = op
	_message("Carregando e validando…" if op == "load" else "Processando salvamento…", true)
	_progress.show()
	return true


func _revision_page() -> void:
	if _selected.is_empty():
		return
	_page("Revisões · " + String(_selected.name))
	_label(_screen, "Escolha uma revisão para validar e abrir. A revisão atual é destacada.")
	var data := _backend.storage_revisions(_selected.id)
	if data.has("error"):
		_message(data.error)
		return
	var rows: Array = data.get("rows", [])
	var list := ItemList.new()
	list.custom_minimum_size.y = 260
	_screen.add_child(list)
	var details := _label(_screen, "")
	for r: Dictionary in rows:
		var current := " · atual" if r.id == _selected.revision else ""
		list.add_item("#%d · %s · %s · %.2f MiB%s" % [
			r.number, KINDS[r.kind], INTEGRITY.get(r.status, r.status), r.bytes / 1048576.0, current])
	var show_details := func(index: int) -> void:
		var r: Dictionary = rows[index]
		details.text = "%s · %.2f s simulados · formato %d" % [_local_date(r.created), r.seconds, r.version]
	list.item_selected.connect(show_details)
	if not rows.is_empty():
		list.select(0)
		show_details.call(0)
	var activate := func() -> void:
		var picked := list.get_selected_items()
		if not picked.is_empty():
			_load(_selected.id, rows[picked[0]].id)
	list.item_activated.connect(func(_index: int) -> void: activate.call())
	_button(_screen, "Abrir revisão selecionada", activate)
	_button(_screen, "Voltar à lista", _world_list)


func _edit_page() -> void:
	_page("Editar universo")
	var name := _entry("Nome", _selected.name)
	var description := _entry("Descrição", _selected.description)
	_button(_screen, "Salvar informações", func() -> void:
		if not _job.is_empty():
			return
		var error := _backend.storage_admin("rename", _selected.id, name.text, description.text)
		if error.is_empty():
			_reload()
			_world_list()
			_message("Informações salvas.")
		else:
			_message(error))


func _duplicate_page() -> void:
	_page("Duplicar universo")
	var name := _entry("Nome do novo universo", _selected.name + " · cópia")
	_button(_screen, "Criar cópia independente", func() -> void: _begin("duplicate", _selected.id, 0, name.text))


func _archive_selected() -> void:
	if not _job.is_empty() or _selected.is_empty():
		return
	var id: int = _selected.id
	var dialog := _dialog("Excluir da lista", "Remover este universo da lista? Os arquivos ficam arquivados no diretório de dados.")
	dialog.confirmed.connect(func() -> void:
		var error := _backend.storage_admin("archive", id, "", "")
		_reload()
		_home()
		_message("Universo arquivado." if error.is_empty() else error))
	dialog.popup_centered(Vector2i(520, 155))


func _settings_page() -> void:
	_page("Configurações")
	_reload()
	_label(_screen, "Limite de FPS", 19)
	var fps := OptionButton.new()
	fps.name = "FrameLimit"
	for cap: int in FRAME_LIMITS:
		fps.add_item("Ilimitado" if cap == 0 else "%d FPS" % cap, cap)
	fps.select(maxi(0, FRAME_LIMITS.find(Engine.max_fps)))
	_screen.add_child(fps)
	_label(_screen, "Salvamento automático", 19)
	var enabled := CheckButton.new()
	enabled.text = "Habilitar autosave"
	enabled.button_pressed = bool(_catalog.get("autosave", true))
	_screen.add_child(enabled)
	var interval := _spin("Intervalo em segundos reais", 1, 86400, _catalog.get("interval", 300))
	var retention := _spin("Revisões automáticas mantidas", 1, 30, _catalog.get("retention", 3))
	var compression := _spin("Nível de compressão Zstandard", 1, 12, _catalog.get("compression", 3))
	_button(_screen, "Aplicar configurações", func() -> void:
		var error := _backend.storage_settings(enabled.button_pressed, int(interval.value), int(retention.value), int(compression.value))
		if error.is_empty():
			var settings := ConfigFile.new()
			settings.set_value("renderizacao", "fps", fps.get_selected_id())
			if settings.save(_directory.path_join("renderizacao.cfg")) == OK:
				Engine.max_fps = fps.get_selected_id()
			else:
				error = "Autosave atualizado. Falha ao gravar o limite de FPS."
		_message("Configurações salvas." if error.is_empty() else error))
	_label(_screen, "Diretório de dados\n" + _directory)
	_label(_screen, "SQLite " + String(_catalog.get("sqlite", "—")) + " · Zstandard " + String(_catalog.get("zstd", "—")))


func _enter(id: int) -> void:
	_sidebar.show()
	_caption.show()
	_active = id
	_after_save = ""
	_was_running = false
	if is_instance_valid(_view):
		remove_child(_view)
		_view.queue_free()
	_view = WORLD_SCENE.instantiate()
	_view.managed_mode = true
	_view._world = _backend
	_view.menu_requested.connect(_pause_menu)
	add_child(_view)
	_view._publish_world()
	var entry := _find_world(id)
	_view._change_mode(int(entry.get("map_mode", 0)))
	_auto_elapsed = 0
	_menu.hide()


func _resume() -> void:
	if _active == 0 or not _after_save.is_empty() or _job=="initial":
		return
	_menu.hide()
	_view.navigation_enabled = true
	if _was_running:
		_backend.lab_control("resume")
	_was_running = false
	_view.dock.sync()


func _save_as_page() -> void:
	_page("Salvar como")
	_label(_screen,"A cópia se torna o universo ativo. O original mantém suas revisões.")
	var desc := _find_world(_active)
	var field := _entry("Nome do novo universo",desc.get("name","Universo")+" · cópia")
	var note := _entry("Descrição",desc.get("description",""))
	_button(_screen,"Salvar cópia",func() -> void: _save_as(field.text,note.text))


func _save_as(title: String,note: String) -> void:
	if title.strip_edges().is_empty():
		_message("Informe um nome para a cópia.")
		return
	_begin("initial",0,0,title.strip_edges(),note,_thumbnail())


func _discard() -> void:
	if not _job.is_empty():
		_message("Aguarde o fim do salvamento.")
		return
	var dialog:=_dialog("Sair sem salvar","Encerrar o jogo e perder as alterações desde a última gravação?")
	dialog.ok_button_text="Sair sem salvar"
	dialog.confirmed.connect(_finish_leave.bind("exit"))
	dialog.popup_centered()


func _pause_menu(settings:=false) -> void:
	if _menu.visible or _active<=0: return
	_view.navigation_enabled = false
	_view._drag_mask = 0
	_was_running = _backend.lab_clock().state == "running"
	if _was_running:
		_backend.lab_control("pause")
	_sidebar_buttons(true)
	_page("Universo em pausa")
	var entry := _find_world(_active)
	_label(_screen, entry.get("name", "Universo"), 24)
	_label(_screen, "Seed " + String(entry.get("seed", "")))
	_menu.show()
	if settings: _settings_page()


func _start_save(kind: String) -> bool:
	if _active == 0 or not _job.is_empty():
		return false
	if kind != "automatic":
		_backend.storage_admin("map", _active, str(_view._selector.selected), "")
	return _begin(kind, _active)


func _save_then(target: String) -> void:
	if _active == 0:
		_finish_leave(target)
		return
	if _backend.lab_clock().state == "running":
		_backend.lab_control("pause")
	if not _job.is_empty():
		_message("Aguarde o fim da operação antes de sair.")
		return
	if not _menu.visible: _pause_menu()
	if _start_save("manual"):
		_after_save = target


func _leave(target: String) -> void:
	if not _job.is_empty():
		_message("Aguarde a conclusão da operação em andamento.", true)
		return
	if _active == 0 or not _backend.storage_dirty():
		_finish_leave(target)
		return
	var dialog := _dialog("Alterações pendentes", "Deseja salvar o estado atual antes de sair?")
	dialog.ok_button_text = "Salvar e sair"
	dialog.add_button("Sair sem salvar", false, "discard")
	dialog.confirmed.connect(_save_then.bind(target))
	dialog.custom_action.connect(func(action: StringName) -> void:
		if action == &"discard":
			dialog.hide()
			dialog.queue_free()
			_finish_leave(target))
	dialog.popup_centered(Vector2i(560, 155))


func _finish_leave(target: String) -> void:
	if target == "exit":
		get_tree().quit()
		return
	if _backend.lab_clock().get("state", "") == "running":
		_backend.lab_control("pause")
	if is_instance_valid(_view):
		remove_child(_view)
		_view.queue_free()
		_view = null
	_active = 0
	_reload()
	_home()


func _process(delta: float) -> void:
	_notice_s = maxf(0, _notice_s - delta)
	_banner.visible = not _menu.visible and (not _job.is_empty() or _notice_s > 0)
	if _job == "generation":
		var generation := _backend.poll_generation()
		if generation.state == "running":
			_progress.value = (float(generation.stage) + float(generation.fraction)) * 10.0
			return
		_job = ""
		if generation.state == "ready":
			_begin("initial", 0, 0, _pending_name, _pending_description, _thumbnail())
		else:
			_message(generation.get("error", "Geração indisponível."))
		return
	if not _job.is_empty():
		var result := _backend.storage_poll()
		if result.state == "running":
			_progress.value = float(result.progress) * 100
			_banner.text = "Salvamento · %d%%" % roundi(_progress.value)
			return
		var completed := _job
		_job = ""
		_progress.hide()
		if result.state == "error":
			_reload()
			if completed == "load":
				_selected = _find_world(_requested_world)
				_revision_page()
			_after_save = ""
			_message(result.error)
			return
		_reload()
		var r: Dictionary = result.revision
		if completed == "initial" and _active>0:
			_active=r.world
			_backend.storage_admin("map",_active,str(_view._selector.selected),"")
			_page("Cópia salva")
			_label(_screen,_find_world(_active).get("name","Universo"),24)
		elif completed == "initial" or completed == "load":
			_enter(r.world)
		elif completed == "duplicate":
			_selected = _find_world(r.world)
			_home()
		elif not _after_save.is_empty():
			var target := _after_save
			_after_save = ""
			_finish_leave(target)
		_message("Revisão #%d · %.2f MiB · %.2f s · %s" % [
			r.number, r.bytes / 1048576.0, r.duration_ms / 1000.0, _local_date(r.created)])
	elif _active > 0:
		_auto_elapsed += delta
		if _auto_elapsed >= 1:
			_auto_elapsed = 0
			if not _menu.visible and _backend.storage_autosave():
				_start_save("automatic")


func _unhandled_key_input(event: InputEvent) -> void:
	if _active > 0 and event is InputEventKey and event.keycode == KEY_ESCAPE and event.pressed and not event.echo:
		if _menu.visible:
			_resume()
		else:
			_pause_menu()
		get_viewport().set_input_as_handled()


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST:
		if _active>0 and not _menu.visible: _pause_menu()
		_leave("exit")


func _dialog(title: String, message: String) -> ConfirmationDialog:
	if is_instance_valid(_close_dialog):
		_close_dialog.queue_free()
	var dialog := ConfirmationDialog.new()
	dialog.title = title
	dialog.dialog_text = message
	dialog.confirmed.connect(dialog.queue_free)
	dialog.canceled.connect(dialog.queue_free)
	_close_dialog = dialog
	add_child(dialog)
	return dialog


func _message(message: String, busy := false) -> void:
	_notice.text = message
	_notice.visible = not message.is_empty()
	_banner.text = message
	_notice_s = 5
	_progress.visible = busy
	if busy:
		_progress.value = 0


func _clear(node: Node) -> void:
	for child in node.get_children():
		node.remove_child(child)
		child.queue_free()


func _local_date(utc: String) -> String:
	if utc.is_empty():
		return "—"
	var timezone := Time.get_time_zone_from_system()
	var instant := Time.get_unix_time_from_datetime_string(utc.replace(" ", "T")) + int(timezone.bias) * 60
	var local := Time.get_datetime_dict_from_unix_time(instant)
	return "%02d/%02d/%04d %02d:%02d" % [local.day, local.month, local.year, local.hour, local.minute]


func _label(parent: Control, text: String, font := 17) -> Label:
	var label := Label.new()
	label.text = text
	label.add_theme_font_size_override("font_size", font)
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(label)
	return label


func _button(parent: Control, text: String, action: Callable) -> Button:
	var button := Button.new()
	button.text = text
	button.custom_minimum_size.y = 38
	button.pressed.connect(action)
	parent.add_child(button)
	return button


func _entry(title: String, value: String) -> LineEdit:
	_label(_screen, title)
	var field := LineEdit.new()
	field.text = value
	_screen.add_child(field)
	return field


func _spin(title: String, low: int, high: int, value: int) -> SpinBox:
	_label(_screen, title)
	var field := SpinBox.new()
	field.min_value = low
	field.max_value = high
	field.step = 1
	field.value = value
	_screen.add_child(field)
	return field
