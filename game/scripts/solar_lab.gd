extends VBoxContainer

const Plot = preload("res://rendering/thermal_plot.gd")
const SEASONS := ["Primavera", "Verão", "Outono", "Inverno"]
const POLAR := ["", "Dia polar", "Noite polar", "Sol no horizonte"]
const UNITS := ["W/m²", "K", "MJ/m²", "MJ/m²", "MJ/m²", "J/m²"]

var cell := Vector2i(-1, -1)
var _world: XYWorld
var _pages: Array[VBoxContainer] = []
var _nav := OptionButton.new()
var _graph := OptionButton.new()
var _span := OptionButton.new()
var _plot := Plot.new()
var _latitude: SpinBox
var _initial_hour: SpinBox
var _experiment_lat: SpinBox
var _day: SpinBox
var _hour: SpinBox
var _slope: SpinBox
var _aspect: SpinBox
var _live: Label
var _preview: Label
var _message: Label
var _legend: Label
var _balance: Label
var _samples: Array[Dictionary] = []
var _curves: Array = []
var _annual := false
var _elapsed := 0.0


static func time_text(seconds: float) -> String:
	var s := floori(seconds)
	return "%02d:%02d:%02d" % [floori(s / 3600.0), floori(s / 60.0) % 60, s % 60]


static func _day_text(s: Dictionary) -> String:
	if s.polar != 0:
		return POLAR[s.polar]
	return "Nascer %s  ·  Pôr %s" % [time_text(s.sunrise), time_text(s.sunset)]


func _label(parent: Control, text: String) -> Label:
	var label := Label.new()
	label.text = text
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.size_flags_horizontal = SIZE_EXPAND_FILL
	parent.add_child(label)
	return label


func _row(parent: Control) -> HBoxContainer:
	var row := HBoxContainer.new()
	parent.add_child(row)
	return row


func _button(parent: Control, text: String, action: Callable) -> void:
	var button := Button.new()
	button.text = text
	button.pressed.connect(action)
	button.size_flags_horizontal = SIZE_EXPAND_FILL
	parent.add_child(button)


func _field(parent: Control, caption: String, low: float, high: float, value: float, step := 0.1) -> SpinBox:
	var row := _row(parent)
	_label(row, caption)
	var box := SpinBox.new()
	box.min_value = low
	box.max_value = high
	box.step = step
	box.value = value
	box.custom_minimum_size.x = 120
	row.add_child(box)
	return box


func setup() -> void:
	add_child(_nav)
	for title: String in ["Região do universo", "Prévia isolada · posição solar", "Amostras · 1 m² cada", "Gráficos da prévia"]:
		_nav.add_item(title)
		var page := VBoxContainer.new()
		_pages.append(page)
		page.add_theme_constant_override("separation", 7)
		add_child(page)
	_nav.item_selected.connect(_show_page)
	var region := _pages[0]
	_live = _label(region, "")
	_latitude = _field(region, "Latitude regional (°)", -90, 90, 0)
	_initial_hour = _field(region, "Hora inicial · só no tick 0", 0, 23.99, 12, 0.01)
	_button(region, "Aplicar ao universo", _configure)
	_button(region, "Ativar região da célula selecionada", _activate)
	_message = _label(region, "Escolha uma célula no mapa. Cada região ativa troca energia com o Sol e o espaço.")
	_message.modulate = Color("#f3cd94")
	var preview := _pages[1]
	_experiment_lat = _field(preview, "Latitude experimental (°)", -90, 90, 0)
	_day = _field(preview, "Dia inicial do ano", 1, 365, 1, 1)
	_hour = _field(preview, "Hora solar (h decimais)", 0, 23.99, 12, 0.01)
	_slope = _field(preview, "Inclinação da face (°)", 0, 90, 0)
	_aspect = _field(preview, "Orientação · N 0° / E 90°", 0, 360, 0)
	for box: SpinBox in [_experiment_lat, _day, _hour, _slope, _aspect]:
		box.value_changed.connect(_read_preview)
	_preview = _label(preview, "")
	_preview.modulate = Color("#98decd")
	_button(preview, "Configurar amostras", _show_page.bind(2))
	_label(preview, "A prévia usa seu próprio horário. Os gráficos começam à meia-noite do dia selecionado.")
	var samples := _pages[2]
	for i in 2:
		var row := _row(samples)
		_label(row, "Amostra " + ("A" if i == 0 else "B")).modulate = Plot.SERIES_COLORS[i]
		var material := OptionButton.new()
		material.custom_minimum_size.x = 175
		row.add_child(material)
		_samples.append({"material": material, "mass": _field(samples, "Massa (kg)", 1, 100000, 150),
			"kelvin": _field(samples, "Temperatura (K)", 0, 2000, 293.15, 0.01),
			"albedo": _field(samples, "Albedo", 0, 1, 0, 0.01),
			"emissivity": _field(samples, "Emissividade", 0, 1, 0, 0.01)})
		material.item_selected.connect(_material_changed.bind(i))
		if i == 0:
			samples.add_child(HSeparator.new())
	_button(samples, "Comparar amostras", _show_page.bind(3))
	_label(samples, "A água usa a fração de gelo enquanto os coeficientes estiverem nos valores do catálogo. Alterá-los fixa os dois.")
	var graphs := _pages[3]
	var controls := _row(graphs)
	controls.add_child(_span)
	_span.add_item("24 horas")
	_span.add_item("1 ano")
	_span.item_selected.connect(func(_i: int) -> void: _compare())
	controls.add_child(_graph)
	_graph.size_flags_horizontal = SIZE_EXPAND_FILL
	for title: String in ["Irradiância", "Temperatura", "Energia absorvida", "Energia emitida", "Balanço · Δ energia", "Resíduo"]:
		_graph.add_item(title)
	_graph.select(1)
	_graph.item_selected.connect(_draw_plot)
	_legend = _label(graphs, "")
	_plot.custom_minimum_size.y = 176
	_plot.empty_message = "Amostra fora do domínio de 0 a 2.000 K."
	graphs.add_child(_plot)
	_balance = _label(graphs, "")
	_balance.add_theme_font_size_override("font_size", 14)
	_button(graphs, "Editar condições da prévia", _show_page.bind(1))
	_show_page(0)


func set_world(world: XYWorld) -> void:
	_world = world
	cell = Vector2i(-1, -1)
	var s := world.solar_info()
	_latitude.value = s.latitude
	_initial_hour.value = s.epoch / 3600.0
	_experiment_lat.value = s.latitude
	for i in 2:
		var choice: OptionButton = _samples[i].material
		choice.clear()
		for id in 11:
			choice.add_item(world.material_properties(id).material, id)
		choice.select(7 if i == 0 else 10)
		_material_changed(choice.selected, i)
	_show_page(0)
	_read_preview()


func _material_changed(id: int, i: int) -> void:
	var props := _world.material_properties(id)
	_samples[i].albedo.value = props.albedo
	_samples[i].emissivity.value = props.emissivity


func _show_page(index: int) -> void:
	_nav.select(index)
	for i in _pages.size():
		_pages[i].visible = i == index
	if index == 3:
		_compare()
	elif index == 1:
		_read_preview()
	_elapsed = 0


func _configure() -> void:
	var epoch := _initial_hour.value * 3600 if _world.lab_clock().tick == 0 else float(_world.solar_info().epoch)
	_message.text = "Parâmetros aplicados." if _world.solar_configure(_latitude.value, epoch) else "Confira a latitude e o horário."
	_elapsed = 0


func _activate() -> void:
	if cell.x < 0:
		_message.text = "Selecione uma célula no mapa."
	elif _world.thermal_activate(cell):
		_message.text = "Região ativada. Inicie o relógio para acompanhar as trocas de energia."
	else:
		_message.text = "Região já ativa ou limite de 16 regiões atingido."
	_elapsed = 0


func refresh(delta: float) -> void:
	_elapsed -= delta
	if _elapsed > 0 or _nav.selected != 0:
		return
	_elapsed = 0.4
	var s := _world.solar_info()
	_initial_hour.editable = _world.lab_clock().tick == 0
	_live.text = ("Latitude %+.2f° · %s\nÓrbita %.2f° · declinação %+.2f°\nAltura %+.2f° · azimute %.2f°\n%s\nLuz %s · noite %s\nIncidente %.3f MJ · refletida %.3f MJ") % [
		s.latitude, SEASONS[s.season], s.longitude, s.declination, s.height, s.azimuth,
		_day_text(s), time_text(s.daylight), time_text(86400 - s.daylight), s.incident_j / 1e6, s.reflected_j / 1e6]


func _read_preview(_value := 0.0) -> void:
	if not is_instance_valid(_world):
		return
	var s := _world.solar_preview(_experiment_lat.value, _day.value, _hour.value, _slope.value, _aspect.value)
	_preview.text = ("%s · %s · órbita %.2f°\nAltura %+.1f° · azimute %.1f°\n%s · luz %s\nHorizontal %.1f W/m² · face %.1f W/m²") % [
		time_text(s.local_s), SEASONS[s.season], s.longitude, s.height, s.azimuth,
		_day_text(s), time_text(s.daylight), s.irradiance, s.tilted]


func _compare() -> void:
	_annual = _span.selected == 1
	var config := {"latitude": _experiment_lat.value, "day": _day.value, "annual": _annual,
		"slope": _slope.value, "aspect": _aspect.value}
	_curves.clear()
	_balance.text = ""
	var names := PackedStringArray()
	for f: Dictionary in _samples:
		var id: int = f.material.get_selected_id()
		var props := _world.material_properties(id)
		names.append(props.material)
		var options := {"id": id, "kelvin": f.kelvin.value, "mass": f.mass.value,
			"albedo": f.albedo.value, "emissivity": f.emissivity.value,
			"automatic": is_equal_approx(f.albedo.value, props.albedo) and is_equal_approx(f.emissivity.value, props.emissivity)}
		var data := _world.solar_series(config, options)
		if data.is_empty():
			_curves.clear()
			_legend.text = "Revise a massa, a temperatura e a emissividade."
			_balance.text = ""
			_plot.display([], [], "")
			return
		_curves.append(data)
		var end: Array = data.back()
		var prefix := "A" if _curves.size() == 1 else "B"
		_balance.text += "%s · %s · %.2f K · Δ %.3f MJ/m²\nAbs. %.3f · emit. %.3f MJ/m² · erro %s J/m²\n" % [
			prefix, props.material, end[2], end[5]/1e6, end[3]/1e6, end[4]/1e6, _residual(end[6])]
	_legend.text = "Verde · %s     |     Laranja · %s\n%+.1f° · dia %d · face %.1f° / %.1f°" % [
		names[0], names[1], config.latitude, config.day, config.slope, config.aspect]
	_draw_plot(_graph.selected)


func _residual(value: float) -> String:
	if value == 0:
		return "0"
	var exponent := floori(log(absf(value)) / log(10.0))
	return "%.1fe%d" % [value / pow(10.0, exponent), exponent]


func _draw_plot(index: int) -> void:
	if _curves.size() != 2:
		return
	var rows := []
	var unit: String = UNITS[index]
	if index == 0 and _annual:
		unit += " · média por intervalo"
	var divisor := 1e6 if index in [2, 3, 4] else 1.0
	for i in _curves[0].size():
		var a: Array = _curves[0][i]
		var b: Array = _curves[1][i]
		var row := [a[0] / (86400 if _annual else 3600), a[index + 1] / divisor]
		if index != 0:
			row.append(b[index + 1] / divisor)
		rows.append(row)
	_plot.time_unit = "dias" if _annual else "horas"
	_plot.display(rows, ["A e B"] if index == 0 else ["A", "B"], unit)
