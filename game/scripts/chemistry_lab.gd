extends VBoxContainer

const Plot = preload("res://rendering/thermal_plot.gd")
const PHASES := ["sólida", "líquida", "gasosa", "aquosa"]
const CONDITIONS := ["Requer pulso de ativação e os dois gases.", "Requer água líquida e os dois íons.",
	"Requer água líquida abaixo da saturação.", "Requer solução acima da saturação."]

var _world: XYWorld
var _cell := Vector2i(-1, -1)
var _elements: Array
var _species: Array
var _reactions: Array
var _by_id := {}
var _a := OptionButton.new()
var _b := OptionButton.new()
var _substance := OptionButton.new()
var _unit := OptionButton.new()
var _reaction := OptionButton.new()
var _element := OptionButton.new()
var _catalog_species := OptionButton.new()
var _nav := OptionButton.new()
var _graph := OptionButton.new()
var _plot := Plot.new()
var _pages: Array[VBoxContainer] = []
var _message: Label
var _headline: Label
var _reading: Label
var _ledger: Label
var _catalog_text: Label
var _rule_text: Label
var _legend: Label
var _temperature: SpinBox
var _volume: SpinBox
var _amount: SpinBox
var _energy: SpinBox
var _thermal_id: SpinBox
var _sampled_at := -1.0
var _refresh_at := 0
var _history: Array = []


func setup() -> void:
	_headline = _label(self, "Crie um reservatório para montar o experimento.")
	_headline.add_theme_font_size_override("font_size", 16)
	var pair := HBoxContainer.new()
	add_child(pair)
	for choice: OptionButton in [_a, _b]:
		choice.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		pair.add_child(choice)
	_a.item_selected.connect(func(_index: int) -> void: _clear_history())
	add_child(_nav)
	for page_name: String in ["Bancada", "Leituras e balanços", "Gráficos", "Catálogos"]:
		_nav.add_item(page_name)
		var page := VBoxContainer.new()
		page.add_theme_constant_override("separation", 7)
		_pages.append(page)
		add_child(page)
	_nav.item_selected.connect(_show_page)
	_message = _label(self, "")
	_message.modulate = Color("#ffd494")
	move_child(_message, 3)
	_setup_bench(_pages[0])
	_reading = _label(_pages[1], "")
	_ledger = _label(_pages[1], "")
	_ledger.modulate = Color("#aad5cb")
	var graph_page := _pages[2]
	graph_page.add_child(_graph)
	for title: String in ["Temperatura de A", "Energia térmica e química de A", "Estoque de H₂, O₂ e H₂O", "Espécie escolhida na bancada"]:
		_graph.add_item(title)
	_graph.item_selected.connect(func(_index: int) -> void: _refresh_graph())
	_legend = _label(graph_page, "")
	_plot.custom_minimum_size.y = 180
	_plot.empty_message = "Inicie o relógio e aguarde duas leituras."
	graph_page.add_child(_plot)
	var catalog_page := _pages[3]
	_field(catalog_page, "Elemento", _element)
	_field(catalog_page, "Substância", _catalog_species)
	_element.item_selected.connect(_show_element)
	_catalog_species.item_selected.connect(_show_species)
	_catalog_text = _label(catalog_page, "")
	_show_page(0)


func _setup_bench(page: VBoxContainer) -> void:
	_heading(page, "Reservatórios")
	_temperature = _number(page, "Temperatura inicial (K)", 0, 2000, 0.01, 298.15)
	_volume = _number(page, "Volume em m³ (0 = estimar pela água)", 0, 1e6, 0.000001, 0.001)
	_buttons(page, [["Criar reservatório", _create], ["Vincular A ao chunk", _locate]])
	_heading(page, "Matéria")
	_field(page, "Substância", _substance)
	var row := HBoxContainer.new()
	page.add_child(row)
	_label(row, "Quantidade")
	_amount = _spin(0, 1e9, 0.000001, 1)
	row.add_child(_amount)
	_unit.add_item("mol")
	_unit.add_item("kg")
	row.add_child(_unit)
	_substance.item_selected.connect(func(_index: int) -> void: _clear_history())
	_buttons(page, [["Adicionar a A", _add], ["Retirar de A", _move.bind("withdraw")]])
	_buttons(page, [["Transferir A → B", _move.bind("transfer")], ["Misturar A em B", _move.bind("mix")]])
	_heading(page, "Energia e reações")
	_energy = _number(page, "Energia em J (±)", -1e10, 1e10, 0.01, 100)
	_buttons(page, [["Aquecer / resfriar A", _heat], ["Pulso de ativação", _spark]])
	_thermal_id = _number(page, "ID do reservatório da aba Térmica", 1, 100000, 1, 1)
	_buttons(page, [["Trocar calor com a Térmica", _exchange]])
	_field(page, "Reação em A", _reaction)
	_reaction.item_selected.connect(func(_index: int) -> void: _refresh_at = 0)
	_rule_text = _label(page, "")
	_buttons(page, [["Ativar reação", _enable.bind(true)], ["Desativar", _enable.bind(false)]])


func set_world(world: XYWorld) -> void:
	_world = world
	_cell = Vector2i(-1, -1)
	_elements = world.chemistry_elements()
	_species = world.chemistry_species()
	_reactions = world.chemistry_reactions()
	_by_id.clear()
	for choice: OptionButton in [_element, _catalog_species, _substance, _reaction]:
		choice.clear()
	for e: Dictionary in _elements:
		_element.add_item("%d  %s · %s" % [e.number, e.symbol, e.name], e.number)
	for s: Dictionary in _species:
		_by_id[s.id] = s
		_catalog_species.add_item("%s · %s" % [s.formula, s.name], s.id)
		if s.simulated:
			_substance.add_item("%s · %s" % [s.formula, s.name], s.id)
	for rule: Dictionary in _reactions:
		_reaction.add_item(rule.name, rule.id)
	_load_ids(0)
	_show_element(0)
	_clear_history()
	_message.text = ""


func choose_cell(cell: Vector2i) -> void:
	_cell = cell


func refresh() -> void:
	var now := Time.get_ticks_msec()
	if now < _refresh_at or not is_instance_valid(_world):
		return
	_refresh_at = now + 220
	var report := _world.chemistry_report(_selected(_a))
	_refresh_rule(report)
	if report.is_empty():
		_headline.text = "Crie um reservatório para montar o experimento."
		_reading.text = "Selecione o reservatório A para consultar sua composição."
		_ledger.text = ""
		return
	var position: Vector2i = report.region
	var location := "bancada" if position.x < 0 else "chunk (%d, %d)" % [position.x, position.y]
	_headline.text = "A #%d · %s · %.2f K · %s kg" % [_selected(_a), location, report.kelvin, _n(report.kg)]
	var time := float(_world.lab_clock().get("simulated_s", 0))
	if time > _sampled_at:
		_sampled_at = time
		var stock: Dictionary = report.substances
		_history.push_back([time, report.kelvin, report.thermal_j, report.chemical_j, stock.get(2, 0.0),
			stock.get(3, 0.0), stock.get(1, 0.0), stock.get(_substance.get_selected_id(), 0.0)])
		if _history.size() > 120:
			_history.pop_front()
	if _nav.selected == 1:
		_show_readings(report)
	elif _nav.selected == 2:
		_refresh_graph()


func _show_readings(report: Dictionary) -> void:
	var text := PackedStringArray(["%s mol · %s kg · %s C" % [_n(report.mol), _n(report.kg), _n(report.charge_c)],
		"Volume %s m³" % _n(report.volume_m3) if report.has("volume_m3") else "Volume indefinido",
		"Térmica %s J · química %s J" % [_n(report.thermal_j), _n(report.chemical_j)],
		"H₂O · gelo %.1f%% · líquido %.1f%% · vapor %.1f%%" % [100 * report.solid, 100 * report.liquid, 100 * report.vapor],
		"pH ideal estimado %.3f · atividade aproximada" % report.ph if report.has("ph") else "pH indisponível nas condições atuais",
		"Excesso H⁺ − OH⁻ %s mol" % _n(report.excess_acid_mol)])
	if report.has("salt_saturation"):
		text.append("NaCl · %.3f de saturação · ref. %.4f mol/kg de água" % [report.salt_saturation, report.salt_limit_mol_kg])
	for id: int in report.substances:
		var concentration := " · %s mol/m³" % _n(report.concentrations[id]) if report.concentrations.has(id) else ""
		text.append("%s   %s mol%s" % [_by_id[id].formula, _n(report.substances[id]), concentration])
	text.append("Elementos (mol de átomos)\n" + _values(report.elements))
	for rule: Dictionary in _reactions:
		var extent: float = report.extents[rule.id]
		if extent > 0:
			text.append("%s · avanço %s mol" % [rule.name, _n(extent)])
	_reading.text = "\n".join(text)
	var b := _world.chemistry_balance()
	var lines := PackedStringArray(["Balanço do laboratório químico",
		"Entradas   %s kg · %s C · %s J" % [_n(b.incoming.kg), _n(b.incoming.charge_c), _n(b.incoming.thermal_j + b.incoming.chemical_j)],
		"Saídas      %s kg · %s C · %s J" % [_n(b.outgoing.kg), _n(b.outgoing.charge_c), _n(b.outgoing.thermal_j + b.outgoing.chemical_j)],
		"Calor de reações %s J · ativação %s J" % [_n(b.reaction_heat_j), _n(b.activation_j)],
		"Resíduos   %s kg · %s C · %s J" % [_n(b.residual.kg), _n(b.residual.charge_c), _n(b.energy_residual_j)]])
	if not b.residual.elements.is_empty():
		lines.append("Resíduos por elemento (mol)\n" + _values(b.residual.elements))
	if not b.residual.substances.is_empty():
		var residuals := {}
		for id: int in b.residual.substances:
			residuals[_by_id[id].formula] = b.residual.substances[id]
		lines.append("Resíduos por espécie após reações (mol)\n" + _values(residuals))
	_ledger.text = "\n".join(lines)


func _n(value: float) -> String:
	if value != 0.0 and (absf(value) < 0.001 or absf(value) >= 1000000):
		var exponent := floori(log(absf(value)) / log(10.0))
		return "%se%d" % [String.num(value / pow(10.0, exponent), 5), exponent]
	return String.num(value, 7)


func _values(values: Dictionary) -> String:
	var lines := PackedStringArray()
	for key: String in values:
		lines.append("%s %s" % [key, _n(values[key])])
	return " · ".join(lines) if not lines.is_empty() else "—"


func _refresh_graph() -> void:
	var names: Array
	var columns: Array
	var unit := "mol"
	match _graph.selected:
		1:
			names = ["Térmica", "Química"]
			columns = [2, 3]
			unit = "J"
		2:
			names = ["H₂", "O₂", "H₂O"]
			columns = [4, 5, 6]
		3:
			names = [_substance.get_item_text(_substance.selected) if _substance.selected >= 0 else "Espécie"]
			columns = [7]
		_:
			names = ["Temperatura"]
			columns = [1]
			unit = "K"
	var samples: Array = []
	for sample: Array in _history:
		var row := [sample[0]]
		for column: int in columns:
			row.append(sample[column])
		samples.append(row)
	_legend.text = ["Ciano", "Ciano / âmbar", "Ciano / âmbar / lilás"][names.size() - 1] + " · " + " / ".join(names)
	_plot.display(samples, names, unit)


func _show_element(index: int) -> void:
	if index < 0 or index >= _elements.size():
		return
	var e: Dictionary = _elements[index]
	var weight := "Peso atômico padrão %s ± %s" % [_n(e.low), _n(e.uncertainty)]
	if e.kind == 1:
		weight = "Intervalo padrão [%s, %s]" % [_n(e.low), _n(e.high)]
	elif e.kind == 2:
		weight = "Isótopo %d · %s ± %s Da%s" % [e.isotope, _n(e.low), _n(e.uncertainty), " (estimado)" if e.estimated else ""]
	var group := " · grupo %d" % e.group if e.group != 0 else ""
	_catalog_text.text = "%s · %s · Z %d\n%s · período %d%s\n%s\nMassa molar do modelo %s g/mol\n%s\nOxidação %s" % [
		e.symbol, e.name, e.number, e.classification, e.period, group, weight, _n(e.g_mol),
		"Apenas isótopos radioativos" if e.radioactive else "Possui isótopo estável",
		e.oxidation if not String(e.oxidation).is_empty() else "sem dado confirmado no catálogo"]


func _show_species(index: int) -> void:
	if index < 0 or index >= _species.size():
		return
	var s: Dictionary = _species[index]
	var phases := PackedStringArray()
	for i in PHASES.size():
		if int(s.phases) & (1 << i):
			phases.append(PHASES[i])
	var enthalpy := "%s kJ/mol" % _n(s.formation_j_mol / 1000) if s.has("formation_j_mol") else "sem dado no modelo"
	_catalog_text.text = "%s · %s\n%s\nComposição %s\nMassa molar %s g/mol · carga %d\nFases %s\nEntalpia padrão de formação %s\n%s" % [
		s.formula, s.name, "Simulada na bancada" if s.simulated else "Entrada de catálogo",
		_values(s.atoms), _n(s.kg_mol * 1000), s.charge, ", ".join(phases), enthalpy, s.source]


func _refresh_rule(report: Dictionary) -> void:
	var index := _reaction.selected
	if index < 0 or index >= _reactions.size():
		return
	var r: Dictionary = _reactions[index]
	var state := "Ativa" if int(report.get("enabled", 0)) & (1 << int(r.id)) else "Desativada"
	var limit := "\nLimite pelo estoque atual %s mol" % _n(report.limits[index]) if report.has("limits") else ""
	_rule_text.text = "%s\n%s · ΔH° %.3f kJ/mol\n%s%s" % [r.equation, state, r.delta_j_mol / 1000, CONDITIONS[r.model], limit]


func _show_page(index: int) -> void:
	for i in _pages.size():
		_pages[i].visible = i == index
	_refresh_at = 0


func _load_ids(preferred: int) -> void:
	var previous_b := _selected(_b)
	var ids := _world.chemistry_ids()
	_a.clear()
	_b.clear()
	_a.add_item("A · selecionar", 0)
	_b.add_item("B · destino", 0)
	for id: int in ids:
		_a.add_item("A · #%d" % id, id)
		_b.add_item("B · #%d" % id, id)
	_a.select(preferred if preferred > 0 else mini(1, ids.size()))
	_b.select(previous_b if ids.has(previous_b) else 0)


func _create() -> void:
	var id := _world.chemistry_create(_temperature.value, _volume.value)
	if id > 0:
		_load_ids(id)
		_clear_history()
	_status(id > 0, "Reservatório #%d criado." % id, "Não foi possível criar o reservatório.")


func _add() -> void:
	var accepted := _world.chemistry_add(_selected(_a), _substance.get_selected_id(), _amount.value, _unit.selected == 1)
	_status(accepted, "Entrada de matéria registrada.", "Verifique a quantidade e o solvente em A.")


func _move(action: String) -> void:
	var accepted := _world.chemistry_move(action, _selected(_a), _selected(_b), _substance.get_selected_id(),
		_amount.value, _unit.selected == 1)
	var message := "Saída de matéria registrada." if action == "withdraw" else "Transferência interna concluída."
	_status(accepted, message, "Verifique o estoque, o solvente e os reservatórios selecionados.")


func _heat() -> void:
	_status(_world.chemistry_heat(_selected(_a), _energy.value), "Fluxo de energia registrado.", "Verifique a energia e o estoque de A.")


func _exchange() -> void:
	_status(_world.chemistry_exchange(_selected(_a), int(_thermal_id.value), _energy.value),
		"Calor transferido entre as bancadas.", "Verifique o ID térmico, a energia disponível e a fronteira térmica.")


func _spark() -> void:
	_status(_world.chemistry_spark(_selected(_a), _energy.value), "Pulso de ativação registrado.", "O pulso requer energia positiva, H₂ e O₂ em A.")


func _enable(on: bool) -> void:
	var accepted := _world.chemistry_enable(_selected(_a), _reaction.get_selected_id(), on)
	_status(accepted, "Reação agendada. Use o relógio para avançar." if on else "Reação desativada.", "Selecione A e uma reação.")


func _locate() -> void:
	_status(_world.chemistry_locate(_selected(_a), _cell), "Reservatório vinculado ao chunk.", "Selecione A e clique em uma célula do mapa.")


func _status(accepted: bool, success: String, failure: String) -> void:
	_message.text = success if accepted else failure
	_refresh_at = 0


func _selected(choice: OptionButton) -> int:
	return maxi(0, choice.get_selected_id())


func _clear_history() -> void:
	_history.clear()
	_sampled_at = -1
	_refresh_at = 0


func _label(parent: Control, value: String) -> Label:
	var caption := Label.new()
	caption.text = value
	caption.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(caption)
	return caption


func _heading(parent: Control, value: String) -> void:
	parent.add_child(HSeparator.new())
	_label(parent, value).add_theme_font_size_override("font_size", 17)


func _field(parent: Control, title: String, field: Control) -> void:
	_label(parent, title)
	parent.add_child(field)


func _spin(minimum: float, maximum: float, step: float, value: float) -> SpinBox:
	var spin := SpinBox.new()
	spin.min_value = minimum
	spin.max_value = maximum
	spin.step = step
	spin.value = value
	spin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	return spin


func _number(parent: Control, title: String, minimum: float, maximum: float, step: float, value: float) -> SpinBox:
	var spin := _spin(minimum, maximum, step, value)
	_field(parent, title, spin)
	return spin


func _buttons(parent: Control, actions: Array) -> void:
	var row := HBoxContainer.new()
	parent.add_child(row)
	for action: Array in actions:
		var button := Button.new()
		button.text = action[0]
		button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		button.pressed.connect(action[1])
		row.add_child(button)
