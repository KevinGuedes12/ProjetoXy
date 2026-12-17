extends VBoxContainer

const OPS := ["water","heat","salt","vapor","pour","dissolve","specific"]
var world: XYWorld
var cell := Vector2i.ZERO
var wait_s := 0.0
var reading := Label.new()
var balance := Label.new()
var hint := Label.new()
var op := OptionButton.new()
var amount := SpinBox.new()
var vessel := SpinBox.new()
var ion := OptionButton.new()
var plot := Control.new()
var history: Array[Vector3] = []
var last_step := -1


func setup() -> void:
	for label in [reading,balance,hint]:
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.add_theme_font_size_override("font_size",14)
	hint.modulate = Color("#ffda97")
	add_child(hint)
	add_child(reading)
	for title in ["Adicionar água a 20 °C (kg)", "Trocar calor com a água (MJ)", "Adicionar NaCl dissolvido (mol)", "Alterar vapor do ar (kg)", "Do tanque térmico (kg)", "Da solução química (mol)", "Calor por massa (kJ/kg)"]:
		op.add_item(title)
	add_child(op)
	var row := HBoxContainer.new()
	add_child(row)
	vessel.min_value = 1
	vessel.max_value = 100000
	vessel.prefix = "ID"
	vessel.visible = false
	row.add_child(vessel)
	for i in 4:
		ion.add_item(["H⁺","OH⁻","Na⁺","Cl⁻"][i],13+i)
	ion.visible = false
	row.add_child(ion)
	amount.min_value = -1e12
	amount.max_value = 1e12
	amount.step = 0.01
	amount.value = 1e6
	amount.size_flags_horizontal = SIZE_EXPAND_FILL
	row.add_child(amount)
	op.item_selected.connect(func(i: int) -> void:
		vessel.visible = i in [4,5]
		ion.visible = i == 5
		amount.value = [1e6,-10000,100,1e7,1,1,-250][i])
	var apply := Button.new()
	apply.text = "Aplicar"
	apply.pressed.connect(run)
	row.add_child(apply)
	plot.custom_minimum_size.y = 76
	plot.draw.connect(draw_plot)
	add_child(plot)
	var legend := Label.new()
	legend.add_theme_font_size_override("font_size",13)
	legend.text = "Azul · água   Branco · gelo   Ouro · solo (kg)"
	add_child(legend)
	balance.modulate = Color("#94d6ce")
	add_child(balance)


func set_world(value: XYWorld) -> void:
	world = value
	choose(Vector2i.ZERO)
	hint.text = "Clique no terreno. Cada alteração afeta este universo."


func choose(point: Vector2i) -> void:
	cell = point
	wait_s = 0
	last_step = -1
	history.clear()
	plot.queue_redraw()


func run() -> void:
	var ok := false
	if op.selected == 6:
		var h := world.water_info(cell,false)
		ok = world.water_command(cell,"heat",amount.value*1000*(h.liquid+h.ice),0,0)
	elif op.selected == 3:
		ok = world.air_command(cell,"gas",4,amount.value,cell)
	else:
		ok = world.water_command(cell,OPS[op.selected],amount.value * (1e6 if op.selected == 1 else 1.0),
			int(vessel.value),ion.get_selected_id())
	hint.text = "Alteração aplicada. Avance 10 s simulados por passo." if ok else "Confira o estoque, a quantidade e o estado térmico."
	wait_s = 0
	last_step = -1


func draw_plot() -> void:
	var box := plot.size
	plot.draw_rect(Rect2(Vector2.ZERO,box),Color("#11202d"))
	var scale_kg := 1.0
	for v in history:
		scale_kg = maxf(scale_kg,maxf(v.x,maxf(v.y,v.z)))
	for series in 3:
		var color: Color = [Color("#49b9fc"),Color.WHITE,Color("#ffb556")][series]
		var prev := Vector2.ZERO
		for i in history.size():
			var pos := Vector2(3 + (box.x-6)*i/maxi(1,history.size()-1),box.y-3-(box.y-6)*history[i][series]/scale_kg)
			if i > 0:
				plot.draw_line(prev,pos,color,2,true)
			else:
				plot.draw_circle(pos,2,color)
			prev = pos


func refresh(delta: float) -> void:
	wait_s -= delta
	if wait_s > 0:
		return
	wait_s = 0.5
	var h := world.water_info(cell,true)
	if h.is_empty():
		return
	if last_step != h.steps:
		last_step = h.steps
		history.append(Vector3(h.liquid,h.ice,h.soil))
		if history.size() > 90:
			history.pop_front()
		plot.queue_redraw()
	reading.text = ("Bacia #%d · %d passos · %.2f ms\nFundo %.2f m · nível %.2f m · local %.3f m\n%.1f m² · %.2f m³ · %.2f K\nLíquido %.3f t · gelo %.3f t\nFluxo L %.2f · S %.2f kg/s\nSolo %.3f t · poros %.2f%% · %.5f mol/kg\nVapor %.2f t · suspensa %.2f t\nEvapora %.4f kg/s · chuva regional %.4f kg/s") % [
		h.id,h.steps,h.ms,h.terrain,h.level,h.local_depth,h.area,h.volume,h.kelvin,h.liquid/1e3,h.ice/1e3,
		h.east,h.south,h.soil/1e3,h.saturation*100,h.mol/h.liquid if h.liquid>0 else 0.0,
		h.vapor/1e3,h.cloud/1e3,h.evap,h.rain]
	balance.text = ("H₂O global %.5f Gt · bancada %.3f kg\nAr e água %.3f PJ · aporte %.3f MJ\nResíduos %.6f kg · %.3f J\nEvaporou %.2f t · condensou %.2f t\nChoveu %.2f t · infiltrou %.2f t\nEscoou %.2f t · entrada %.2f t\nSubsolo %.2f t · recarga %.2f t\nRetorno à superfície %.2f t") % [
		h.mass/1e12,h.experiments,h.energy/1e15,h.input_j/1e6,h.mass_error,h.energy_error,
		h.evaporated/1e3,h.condensed/1e3,h.rained/1e3,h.infiltrated/1e3,h.moved/1e3,h.input/1e3,
		h.deep_kg/1e3,h.recharge_kg/1e3,h.springs_kg/1e3]
