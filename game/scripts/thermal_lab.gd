extends VBoxContainer

const ThermalPlot = preload("res://rendering/thermal_plot.gd")
const HISTORY_LIMIT := 120
const GRAPH_NAMES := [["A", "B"], ["Energia armazenada"], ["Sólida", "Líquida", "Gasosa"], ["A → B"], ["Resíduo"]]
const GRAPH_UNITS := ["°C", "J", "kg", "W", "J"]

var _world: XYWorld
var _cell := Vector2i(-1, -1)
var _a := 0
var _b := 0
var _elapsed := 0.0
var _recorded_step := -1
var _history: Array = []
var _pages: Array[VBoxContainer] = []
var _material := OptionButton.new()
var _phase := OptionButton.new()
var _boundary := OptionButton.new()
var _target := OptionButton.new()
var _kind := OptionButton.new()
var _navigation := OptionButton.new()
var _reservoir_a := OptionButton.new()
var _reservoir_b := OptionButton.new()
var _mass: SpinBox
var _temp: SpinBox
var _area: SpinBox
var _d1: SpinBox
var _d2: SpinBox
var _energy: SpinBox
var _quantity: SpinBox
var _location: Label
var _message: Label
var _reading: Label
var _legend: Label
var _plot := ThermalPlot.new()


func setup() -> void:
	var header := HBoxContainer.new()
	add_child(header)
	_location = _label(header, "Selecione uma célula no mapa.")
	_location.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_button(header, "Ativar chunk", _activate)
	_message = _label(self, "")
	_message.modulate = Color("#ffd494")
	var pair := HBoxContainer.new()
	add_child(pair)
	for choice: OptionButton in [_reservoir_a, _reservoir_b]:
		choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		pair.add_child(choice)
	_reservoir_a.item_selected.connect(func(index: int) -> void: _select_reservoir(0, _reservoir_a.get_item_id(index)))
	_reservoir_b.item_selected.connect(func(index: int) -> void: _select_reservoir(1, _reservoir_b.get_item_id(index)))
	add_child(_navigation)
	for title: String in ["Montagem e comandos", "Leituras e balanços", "Gráficos"]:
		_navigation.add_item(title)
		var page := VBoxContainer.new()
		page.add_theme_constant_override("separation", 6)
		_pages.append(page)
		add_child(page)
	_navigation.item_selected.connect(_show_page)
	var controls := _pages[0]
	var presets := HBoxContainer.new()
	controls.add_child(presets)
	_button(presets, "Montar condução", _setup_conduction)
	_button(presets, "Gelo a 0 °C", _setup_ice)
	_row(controls, "Material", _material)
	for title: String in ["Fase em equilíbrio", "Sólido / gelo", "Líquido", "Vapor"]:
		_phase.add_item(title)
	_row(controls, "Fase inicial da água", _phase)
	_mass = _number(controls, "Massa (kg)", 0.001, 10000, 0.001, 1)
	_temp = _number(controls, "Temperatura inicial (°C)", -273.15, 500, 0.01, 20)
	var creation := HBoxContainer.new()
	controls.add_child(creation)
	_button(creation, "Introduzir A", _create.bind(0))
	_button(creation, "Introduzir B", _create.bind(1))
	_button(creation, "Reiniciar", _reset)
	for item: String in ["Aberto · matéria e energia", "Fechado · só energia", "Isolado · sem troca externa"]:
		_boundary.add_item(item)
	_row(controls, "Fronteira do experimento", _boundary)
	_boundary.item_selected.connect(_set_boundary)
	_area = _number(controls, "Área de contato (m²)", 0.0001, 100, 0.0001, 0.02)
	_d1 = _number(controls, "Distância em A (m)", 0.0001, 100, 0.0001, 0.0002)
	_d2 = _number(controls, "Distância em B (m)", 0.0001, 100, 0.0001, 0.0002)
	var contacts := HBoxContainer.new()
	controls.add_child(contacts)
	_button(contacts, "Conectar A ↔ B", _contact.bind(true))
	_button(contacts, "Desconectar", _contact.bind(false))
	_target.add_item("A")
	_target.add_item("B")
	_row(controls, "Reservatório de origem / alvo", _target)
	_energy = _number(controls, "Energia ou potência (± J ou W)", -1e8, 1e8, 0.1, 41800)
	var heat := HBoxContainer.new()
	controls.add_child(heat)
	_button(heat, "Aplicar J", _heat.bind(false))
	_button(heat, "Definir W", _heat.bind(true))
	_button(heat, "Zerar W", _stop_power)
	_quantity = _number(controls, "Massa a mover (kg)", 0.001, 10000, 0.001, 0.1)
	var matter := HBoxContainer.new()
	controls.add_child(matter)
	_button(matter, "Transferir ao outro", _move_mass.bind(false))
	_button(matter, "Retirar do sistema", _move_mass.bind(true))
	_reading = _label(_pages[1], "")
	_pages[2].add_child(_kind)
	for title: String in ["Temperatura × tempo", "Energia × tempo", "Massa por fase × tempo", "Potência de condução × tempo", "Resíduo de energia × tempo"]:
		_kind.add_item(title)
	_kind.item_selected.connect(func(_index: int) -> void: _refresh_plot())
	_legend = _label(_pages[2], "")
	_plot.custom_minimum_size.y = 192
	_pages[2].add_child(_plot)
	_show_page(0)


func set_world(world: XYWorld) -> void:
	_world = world
	_a = 0
	_b = 0
	_cell = Vector2i(-1, -1)
	_location.text = "Selecione uma célula no mapa."
	_message.text = ""
	_clear_history()
	_material.clear()
	for i in 11:
		var entry := world.material_properties(i)
		_material.add_item(String(entry.material), i)
	_material.select(10)
	_refresh_reservoirs(true)
	_boundary.select(int(_world.thermal_report(_a, _b).boundary))


func _refresh_reservoirs(assign_existing := false) -> void:
	var entries := _world.thermal_reservoirs()
	if assign_existing:
		_a = entries[0].id if not entries.is_empty() else 0
		_b = entries[1].id if entries.size() > 1 else 0
	for side in 2:
		var choice := _reservoir_a if side == 0 else _reservoir_b
		var slot := "A" if side == 0 else "B"
		choice.clear()
		choice.add_item(slot + " · vazio", 0)
		for entry: Dictionary in entries:
			choice.add_item("%s · #%d %s" % [slot, entry.id, entry.material], entry.id)
		var index := choice.get_item_index(_a if side == 0 else _b)
		choice.select(maxi(0, index))


func _select_reservoir(side: int, id: int) -> void:
	if side == 0:
		_a = id
		if id == _b:
			_b = 0
	else:
		_b = id
		if id == _a:
			_a = 0
	_clear_history()
	_refresh_reservoirs()


func choose_cell(cell: Vector2i) -> void:
	_cell = cell
	_location.text = "Célula %d, %d" % [cell.x, cell.y]


func refresh(delta: float) -> void:
	if _world == null:
		return
	_elapsed += delta
	if _elapsed < 0.2:
		return
	_elapsed = 0
	var state := _world.thermal_report(_a, _b)
	_reading.text = _summary(state)
	var step: int = state.steps
	if step != _recorded_step and state.seconds > 0:
		var a: Dictionary = state.a
		var b: Dictionary = state.b
		var totals: Dictionary = state.totals
		_history.append([float(state.seconds), a.get("celsius"),
			b.get("celsius"), float(state.energy.final), float(totals.solid),
			float(totals.liquid), float(totals.gas), float(state.last_w), float(state.energy.residual)])
		if _history.size() > HISTORY_LIMIT:
			_history.pop_front()
		_recorded_step = step
		_refresh_plot()


func _summary(state: Dictionary) -> String:
	var count: int = state.totals.reservoirs
	var out := "%.1f s térmicos · %d %s\n" % [state.seconds, count, "reservatório" if count == 1 else "reservatórios"]
	for slot: Array in [["A", state.a], ["B", state.b]]:
		var row: Dictionary = slot[1]
		if row.is_empty():
			continue
		out += "\n%s · %s · %.4f kg\n" % [slot[0], row.material, row.mass]
		out += "%.2f K / %.2f °C (inicial %.2f °C)\n" % [row.kelvin, row.celsius, row.initial_c]
		out += "c %s · k %.3f W/(m·K)\n" % [
			"%.1f J/(kg·K)" % row.cp if row.cp != null else "em transição", row.conductivity]
		out += "Capacidade %s · %s %.3f J\n" % [
			"%.1f J/K" % row.capacity if row.capacity != null else "patamar",
			"entalpia" if row.water else "energia sensível", row.stored]
		out += "Recebida %.3f J · removida %.3f J\nPotência configurada %.2f W\n" % [row.added, row.removed, row.power]
		if row.water:
			out += "Gelo %.4f kg (%.1f%%) · líquido %.4f kg (%.1f%%)\nVapor %.4f kg (%.1f%%) · latente %.3f J\n" % [
				row.solid, 100.0 * row.solid / row.mass, row.liquid, 100.0 * row.liquid / row.mass,
				row.gas, 100.0 * row.gas / row.mass, row.latent]
	var equilibrium := "—" if state.equilibrium_k == null else "%.2f K" % state.equilibrium_k
	out += "\nContato %s · saldo A → B %.3f J\n%.3f W · %.3f W/m² · equilíbrio %s\n" % [
		"direto" if state.connected else "desconectado", state.conducted, state.last_w, state.flux_w_m2, equilibrium]
	out += _balance("Matéria", "kg", state.matter) + _balance("Energia", "J", state.energy)
	out += "\nMudança de fase acumulada %.4f kg" % state.transformed
	if state.transfer_mass > 0:
		out += "\nÚltima retirada ou transferência · #%d → #%d · %.4f kg · %.3f J" % [
			state.transfer_from, state.transfer_to, state.transfer_mass, state.transfer_j]
	return out


func _balance(name: String, unit: String, values: Dictionary) -> String:
	return "\n%s (%s) · inicial %s · final %s\nEntrou %s · saiu %s · interna %s\nResíduo %s · erro abs. %s / rel. %s\n" % [
		name, unit, String.num(values.initial, 4), String.num(values.final, 4), String.num(values.incoming, 4),
		String.num(values.outgoing, 4), String.num(values.internal, 4), String.num_scientific(values.residual),
		String.num_scientific(values.abs_error), String.num_scientific(values.relative)]


func _show_page(index: int) -> void:
	_navigation.select(index)
	for i in _pages.size():
		_pages[i].visible = i == index


func _refresh_plot() -> void:
	var graph := _kind.selected
	var columns: Array = [[1, 2], [3], [4, 5, 6], [7], [8]][graph]
	var samples: Array = []
	for row: Array in _history:
		var selected: Array = [row[0]]
		for column: int in columns:
			selected.append(row[column])
		samples.append(selected)
	var names := PackedStringArray()
	for i in GRAPH_NAMES[graph].size():
		names.append("%s (%s)" % [GRAPH_NAMES[graph][i], ["ciano", "âmbar", "lilás"][i]])
	_legend.text = "   ·   ".join(names)
	_plot.display(samples, GRAPH_NAMES[graph], GRAPH_UNITS[graph])


func _clear_history() -> void:
	_history.clear()
	_recorded_step = -1
	_refresh_plot()


func _activate() -> void:
	if _world == null or _cell.x < 0:
		_message.text = "Selecione uma célula."
		return
	_message.text = "Chunk ativo com bordas isoladas." if _world.thermal_activate(_cell) else "Chunk já ativo ou limite de regiões atingido."


func _create(slot: int) -> void:
	if _world == null:
		return
	var state := _world.thermal_report(_a, _b)
	if not (state.a if slot == 0 else state.b).is_empty():
		_message.text = "O reservatório já contém matéria."
		return
	var id := _world.thermal_create(_material.get_selected_id(), _mass.value, _temp.value, _phase.selected)
	if id <= 0:
		_message.text = "Use fronteira aberta, massa positiva e fase compatível com a temperatura."
		return
	if slot == 0:
		_a = id
	else:
		_b = id
	_clear_history()
	_refresh_reservoirs()
	_message.text = "Matéria introduzida no reservatório %s." % ("A" if slot == 0 else "B")


func _reset() -> void:
	if _world == null:
		return
	_world.thermal_reset()
	_a = 0
	_b = 0
	_boundary.select(0)
	_clear_history()
	_refresh_reservoirs()
	_message.text = "Experimento térmico reiniciado."


func _setup_conduction() -> void:
	_reset()
	_a = _world.thermal_create(10, 1.0, 80.0, 2)
	_b = _world.thermal_create(10, 1.0, 20.0, 2)
	_refresh_reservoirs()
	_contact(true)
	_boundary.select(2)
	_set_boundary(2)
	_message.text = "Água a 80 °C e 20 °C em contato. Equilíbrio previsto a 50 °C."


func _setup_ice() -> void:
	_reset()
	_a = _world.thermal_create(10, 1.0, 0.0, 1)
	_refresh_reservoirs()
	_target.select(0)
	_energy.value = 166750
	_boundary.select(1)
	_set_boundary(1)
	_message.text = "1 kg de gelo a 0 °C. Aplicar 166.750 J derrete metade."


func _set_boundary(index: int) -> void:
	_world.thermal_boundary(index)


func _contact(connected: bool) -> void:
	var ok := _world.thermal_contact(_a, _b, _area.value, _d1.value, _d2.value, connected)
	_message.text = ("Contato configurado." if connected else "Reservatórios separados.") if ok else "Crie A e B e confira as dimensões do contato."


func _heat(power: bool) -> void:
	var id := _a if _target.selected == 0 else _b
	_message.text = "Potência configurada." if power else "Energia contabilizada."
	if not _world.thermal_heat(id, _energy.value, power):
		_message.text = "Operação recusada. Confira o alvo, a fronteira e a faixa de temperatura."


func _stop_power() -> void:
	var id := _a if _target.selected == 0 else _b
	_message.text = "Potência zerada." if _world.thermal_heat(id, 0, true) else "Selecione um reservatório."


func _move_mass(withdraw: bool) -> void:
	var from := _a if _target.selected == 0 else _b
	var to := 0 if withdraw else (_b if _target.selected == 0 else _a)
	var ok := (withdraw or to > 0) and _world.thermal_matter(from, to, _quantity.value)
	if ok:
		_refresh_reservoirs()
	_message.text = "Massa e energia transportada contabilizadas." if ok else "Confira a massa, a fronteira e os materiais dos reservatórios."


func _label(parent: Control, title: String) -> Label:
	var label := Label.new()
	label.text = title
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(label)
	return label


func _button(parent: Control, title: String, action: Callable) -> void:
	var control := Button.new()
	control.text = title
	control.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	control.pressed.connect(action)
	parent.add_child(control)


func _row(parent: Control, title: String, field: Control) -> void:
	var row := HBoxContainer.new()
	parent.add_child(row)
	_label(row, title).size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(field)


func _number(parent: Control, title: String, low: float, high: float, step: float, initial: float) -> SpinBox:
	var spin := SpinBox.new()
	spin.min_value = low
	spin.max_value = high
	spin.step = step
	spin.value = initial
	spin.custom_minimum_size.x = 111
	_row(parent, title, spin)
	return spin
