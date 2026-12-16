extends PanelContainer

const ExperimentView = preload("res://rendering/experiment_view.gd")
const ThermalLab = preload("res://scripts/thermal_lab.gd")
const SoilLab = preload("res://scripts/soil_lab.gd")
const WaterLab = preload("res://scripts/water_lab.gd")
const AirLab = preload("res://scripts/air_lab.gd")
const SolarLab = preload("res://scripts/solar_lab.gd")
const ChemistryLab = preload("res://scripts/chemistry_lab.gd")
const RATES := [0, 1, 2, 4, 5, 10, 50, 100]
const STATES := {"stopped": "Parado", "running": "Em execução", "paused": "Pausado"}
const CONTACTS := {"air": "No ar", "resting": "Apoiado", "sliding": "Deslizando", "impact": "Impacto"}

var _world: XYWorld
var _overlay: ExperimentView
var _scale := 10.0
var _site := Vector2.INF
var _selected := 0
var _refresh_s := 0.0
var _clock: Label
var _site_label: Label
var _status: Label
var _inspection: Label
var _journal: Label
var _altimeter: ProgressBar
var _altitude_text: Label
var _material := OptionButton.new()
var _speed := OptionButton.new()
var _mass: SpinBox
var _height: SpinBox
var _restitution: SpinBox
var _velocity: Array[SpinBox] = []
var _force: Array[SpinBox] = []
var _controls: Dictionary = {}
var _tabs := TabContainer.new()
var _thermal := ThermalLab.new()
var _soil := SoilLab.new()
var _water := WaterLab.new()
var _air := AirLab.new()
var _solar := SolarLab.new()
var _chemistry := ChemistryLab.new()


func setup(overlay: ExperimentView) -> void:
	_overlay = overlay
	var margin := MarginContainer.new()
	for side: String in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, 14)
	add_child(margin)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 7)
	margin.add_child(column)
	_label(column, "Laboratório físico").add_theme_font_size_override("font_size", 22)
	_clock = _label(column, "Aguardando a geração do mundo.")
	var controls := HBoxContainer.new()
	column.add_child(controls)
	for action: Array in [["start", "Iniciar"], ["pause", "Pausar"], ["resume", "Continuar"], ["step", "+1 tick"]]:
		_controls[action[0]] = _button(controls, action[1], _control.bind(action[0]))
	column.add_child(_speed)
	for rate: int in RATES:
		_speed.add_item("Pausado" if rate == 0 else "%d×" % rate, rate)
	_speed.select(1)
	_speed.item_selected.connect(_change_speed)
	_tabs.size_flags_vertical = Control.SIZE_EXPAND_FILL
	column.add_child(_tabs)
	var experiment := _tab("Experimento")
	_site_label = _label(experiment, "Clique em uma região seca do mapa.")
	_field(experiment, "Material", _material)
	_mass = _number(experiment, "Massa (kg)", 0.01, 100000, 0.01, 10)
	_height = _number(experiment, "Altura inicial (m)", 0, 2000, 0.1, 15)
	_restitution = _number(experiment, "Restituição", 0, 1, 0.01, 0.15)
	_velocity = _vector_fields(experiment, "Velocidade inicial XYZ (m/s)", 200)
	_button(experiment, "Introduzir corpo", _spawn)
	experiment.add_child(HSeparator.new())
	_force = _vector_fields(experiment, "Força XYZ durante 1 tick (N)", 100000)
	var actions := HBoxContainer.new()
	experiment.add_child(actions)
	_button(actions, "Aplicar força", _apply)
	_button(actions, "Remover", _remove)
	_button(actions, "Limpar corpos", _reset)
	var inspection := _tab("Inspeção")
	_altitude_text = _label(inspection, "Altura sobre o terreno")
	_altimeter = ProgressBar.new()
	_altimeter.show_percentage = false
	_altimeter.custom_minimum_size.y = 8
	var track := StyleBoxFlat.new()
	track.bg_color = Color("#34413b")
	var fill := StyleBoxFlat.new()
	fill.bg_color = Color("#ffc97c")
	_altimeter.add_theme_stylebox_override("background", track)
	_altimeter.add_theme_stylebox_override("fill", fill)
	inspection.add_child(_altimeter)
	_inspection = _label(inspection, "Selecione um corpo no mapa.")
	var journal := _tab("Registro")
	_journal = _label(journal, "Sem operações.")
	var thermal := _tab("Térmica")
	thermal.add_child(_thermal)
	_thermal.setup()
	var chemistry := _tab("Química")
	chemistry.add_child(_chemistry)
	_chemistry.setup()
	var solar := _tab("Solar")
	solar.add_child(_solar)
	_solar.setup()
	var air := _tab("Ar")
	air.add_child(_air)
	_air.setup()
	_tab("Água").add_child(_water)
	_water.setup()
	_tab("Solo").add_child(_soil)
	_soil.setup()
	_status = _label(column)
	_status.modulate = Color("#f6d294")


func set_world(world: XYWorld, scale_m: float) -> void:
	_world = world
	_thermal.set_world(world)
	_chemistry.set_world(world)
	_solar.set_world(world)
	_air.set_world(world)
	_water.set_world(world)
	_soil.set_world(world)
	_scale = scale_m
	_selected = 0
	_site = Vector2.INF
	_refresh_s = 0.0
	_material.clear()
	for id in 10:
		var material := _world.material_properties(id)
		_material.add_item(String(material.material).capitalize(), id)
	_material.select(1)
	_site_label.text = "Clique em uma região seca do mapa."
	_status.text = ""


func select_site(position_cells: Vector2, cell: Dictionary, zoom: float) -> void:
	_site = position_cells * _scale
	_thermal.choose_cell(Vector2i(position_cells.floor()))
	_soil.choose(Vector2i(position_cells.floor()))
	_water.choose(Vector2i(position_cells.floor()))
	_air.choose(Vector2i(position_cells.floor()))
	_solar.cell = Vector2i(position_cells.floor())
	_chemistry.choose_cell(Vector2i(position_cells.floor()))
	_site_label.text = "X %.1f m · Y %.1f m · %s" % [_site.x, _site.y, "com água" if cell.wet else "seco"]
	var picked := _overlay.pick(position_cells, zoom) if visible else 0
	if picked != 0 and _tabs.current_tab < 3:
		_selected = picked
		_tabs.current_tab = 1


func display(delta: float, area: Rect2, zoom: float) -> void:
	if not visible or not is_instance_valid(_world):
		return
	if _tabs.current_tab == 3:
		_thermal.refresh(delta)
	elif _tabs.current_tab == 4:
		_chemistry.refresh()
	elif _tabs.current_tab == 5:
		_solar.refresh(delta)
	elif _tabs.current_tab == 6:
		_air.refresh(delta)
	elif _tabs.current_tab == 7:
		_water.refresh(delta)
	elif _tabs.current_tab == 8:
		_soil.refresh(delta)
	_refresh_s -= delta
	if _refresh_s > 0:
		return
	_refresh_s = 1.0 / 24.0
	var clock := _world.lab_clock()
	var viewport := get_viewport().get_viewport_rid()
	var render_cpu := RenderingServer.get_frame_setup_time_cpu() + RenderingServer.viewport_get_measured_render_time_cpu(viewport)
	var render_gpu := RenderingServer.viewport_get_measured_render_time_gpu(viewport)
	_clock.text = ("%s · %d %s · %d %s · %.3f s simulados\n"
		+ "%.1f ticks/s · %.3f ms/tick · pedida %d× · efetiva %.2f×\n"
		+ "%.1f s reais · %d FPS · render CPU %s / GPU %s%s") % [
		STATES[clock.state], clock.bodies, "corpo" if clock.bodies == 1 else "corpos",
		clock.tick, "tick" if clock.tick == 1 else "ticks", clock.simulated_s,
		clock.ticks_per_s, clock.tick_ms, clock.rate, clock.effective, clock.real_s,
		Engine.get_frames_per_second(), _timing(render_cpu), _timing(render_gpu),
		"\nSobrecarga · %d ticks na fila" % clock.pending if clock.overloaded else ""]
	var running: bool = clock.state == "running"
	_controls.start.disabled = clock.state != "stopped"
	_controls.pause.disabled = not running
	_controls.resume.disabled = clock.state != "paused"
	_controls.step.disabled = running
	_speed.select(RATES.find(clock.rate))
	if not String(clock.error).is_empty():
		_status.text = clock.error
	var reading := _world.lab_body(_selected)
	var expanded := area.grow(16.0 / zoom)
	_overlay.display(_world.lab_markers(Rect2(expanded.position * _scale, expanded.size * _scale)),
		reading, _scale, zoom)
	if _tabs.current_tab == 1:
		_inspect(reading)
	elif _tabs.current_tab == 2:
		_show_journal()


func _tab(title: String) -> VBoxContainer:
	var scroll := ScrollContainer.new()
	scroll.name = title
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_tabs.add_child(scroll)
	var column := VBoxContainer.new()
	column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(column)
	return column


func _label(parent: Control, value := "") -> Label:
	var label := Label.new()
	label.text = value
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(label)
	return label


func _button(parent: Control, title: String, handler: Callable) -> Button:
	var button := Button.new()
	button.text = title
	button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	button.pressed.connect(handler)
	parent.add_child(button)
	return button


func _field(parent: VBoxContainer, title: String, field: Control) -> void:
	var row := HBoxContainer.new()
	parent.add_child(row)
	_label(row, title).size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(field)


func _spin(minimum: float, maximum: float, step: float, value: float) -> SpinBox:
	var field := SpinBox.new()
	field.min_value = minimum
	field.max_value = maximum
	field.step = step
	field.value = value
	field.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	return field


func _number(parent: VBoxContainer, title: String, minimum: float, maximum: float, step: float, value: float) -> SpinBox:
	var field := _spin(minimum, maximum, step, value)
	_field(parent, title, field)
	return field


func _vector_fields(parent: VBoxContainer, title: String, limit: float) -> Array[SpinBox]:
	_label(parent, title)
	var row := HBoxContainer.new()
	parent.add_child(row)
	var fields: Array[SpinBox] = []
	for axis: String in ["X", "Y", "Z"]:
		var field := _spin(-limit, limit, 0.1, 0)
		row.add_child(field)
		field.prefix = axis
		fields.append(field)
	return fields


func _vector(fields: Array[SpinBox]) -> Vector3:
	return Vector3(fields[0].value, fields[1].value, fields[2].value)


func _control(action: String) -> void:
	if is_instance_valid(_world):
		_world.lab_control(action)


func _change_speed(index: int) -> void:
	if not is_instance_valid(_world):
		return
	var rate: int = RATES[index]
	_world.lab_speed(rate)



func _spawn() -> void:
	if not is_instance_valid(_world) or not _site.is_finite():
		_status.text = "Selecione o local no mapa."
		return
	var id := _world.lab_spawn(_material.get_selected_id(), _mass.value, _site, _height.value,
		_vector(_velocity), _restitution.value)
	if id == 0:
		_status.text = "Corpo rejeitado. Verifique o local, os valores e o limite de 10.000 corpos."
		return
	_selected = id
	_status.text = "Corpo #%d · matéria externa introduzida." % id
	_tabs.current_tab = 1


func _apply() -> void:
	if not is_instance_valid(_world):
		return
	_status.text = "Força agendada para 1 tick." if _world.lab_force(_selected, _vector(_force)) else "Selecione um corpo ativo."


func _remove() -> void:
	if is_instance_valid(_world) and _world.lab_remove(_selected):
		_status.text = "Corpo #%d removido." % _selected
		_selected = 0
	else:
		_status.text = "Selecione um corpo."


func _reset() -> void:
	_control("reset")
	_selected = 0
	_status.text = "Corpos removidos. Relógio pausado."


func _inspect(body: Dictionary) -> void:
	if body.is_empty():
		_altitude_text.text = "Altura sobre o terreno"
		_altimeter.value = 0
		_inspection.text = "Selecione um corpo no mapa."
		return
	_altitude_text.text = "↑ %.3f m acima do terreno" % body.height
	_altimeter.max_value = maxf(1.0, maxf(body.height, _height.value))
	_altimeter.value = body.height
	_inspection.text = (
		"#%d · %s · matéria externa\n"
		+ "Massa %.3f kg · volume %.6f m³\nPeso %.3f N · restituição %.2f\n"
		+ "XYZ (%.3f, %.3f, %.3f) m\nSolo %.3f m · inclinação %.2f° · %s\n"
		+ "Velocidade %s m/s\nAceleração %s m/s²\nForça resultante %s N\n"
		+ "Força pendente %s N\nMomento %s kg·m/s\n"
		+ "Cinética %.3f J · potencial %.3f J\nMecânica %.3f J\n"
		+ "Perdas estimadas %.3f J · trabalho externo %.3f J\n"
		+ "%s%s · atrito μs %.2f / μk %.2f%s\nCiano · velocidade   |   Laranja · força no plano XY"
	) % [body.id, body.material, body.mass, body.volume, body.weight, body.restitution, body.x, body.y, body.z,
		body.ground, body.slope_deg, "com água" if body.wet else "seco", _components(body.velocity),
		_components(body.acceleration), _components(body.force), _components(body.pending_force),
		_components(body.momentum), body.kinetic, body.potential, body.mechanical, body.loss, body.work,
		CONTACTS[body.contact], " + fronteira" if body.wall else "", body.static_friction, body.kinetic_friction,
		"" if body.active else " · inativo por erro numérico"]


func _show_journal() -> void:
	var events := _world.lab_events()
	var lines := PackedStringArray(["Últimas %d operações de matéria externa" % events.size()])
	for i in range(events.size() - 1, -1, -1):
		var event: Dictionary = events[i]
		lines.append("Tick %d · #%d · %s · %.2f kg · %s" % [event.tick, event.id,
			"introduzido" if event.operation == "introduced" else "removido", event.mass, event.material])
	_journal.text = "\n".join(lines)


func _components(value: Vector3) -> String:
	return "(%.2f, %.2f, %.2f)" % [value.x, value.y, value.z]


func _timing(value: float) -> String:
	return "%.2f ms" % value if value > 0.0 else "—"
