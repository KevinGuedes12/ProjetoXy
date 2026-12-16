extends VBoxContainer

const GASES := ["N₂","O₂","Ar","CO₂","H₂O"]
var world: XYWorld
var cell := Vector2i.ZERO
var target := Vector2i.ZERO
var pick_target := false
var wait_s := 0.0
var reading := Label.new()
var balance := Label.new()
var message := Label.new()
var gas := OptionButton.new()
var amount := SpinBox.new()
var op := OptionButton.new()


func setup() -> void:
	for label in [message,reading,balance]:
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.add_theme_font_size_override("font_size",14)
	message.modulate = Color("#ffd294")
	add_child(message)
	add_child(reading)
	add_child(op)
	for title in ["Adicionar / retirar gás (kg)", "Aquecer / resfriar (MJ)", "Pressão alvo por troca de massa (Pa)", "Transferir mistura para B (kg)"]:
		op.add_item(title)
	var row := HBoxContainer.new()
	add_child(row)
	for title: String in GASES:
		gas.add_item(title)
	row.add_child(gas)
	amount.min_value = -1e12
	amount.max_value = 1e12
	amount.step = 0.01
	amount.value = 1000000
	amount.size_flags_horizontal = SIZE_EXPAND_FILL
	row.add_child(amount)
	op.item_selected.connect(func(i: int) -> void:
		gas.visible = i == 0
		amount.value = [1000000,1000000,101325,1000000][i])
	var apply := Button.new()
	apply.text = "Aplicar"
	apply.pressed.connect(run)
	row.add_child(apply)
	var destination := Button.new()
	destination.text = "Escolher B no próximo clique"
	destination.pressed.connect(func() -> void:
		pick_target = true
		message.text = "Clique em outra região para definir B.")
	add_child(destination)
	balance.modulate = Color("#94d6ce")
	add_child(balance)


func set_world(value: XYWorld) -> void:
	world = value
	cell = Vector2i.ZERO
	target = Vector2i.ZERO
	pick_target = false
	message.text = "Clique no mapa para escolher A. Operações alteram o universo."
	wait_s = 0


func choose(point: Vector2i) -> void:
	if pick_target:
		target = point
		pick_target = false
	else:
		cell = point
	wait_s = 0


func run() -> void:
	var ok := world.air_command(cell, ["gas","heat","pressure","transfer"][op.selected],
		gas.selected, amount.value * (1e6 if op.selected == 1 else 1.0), target)
	message.text = "Operação aplicada. Avance o relógio para observar a difusão." if ok else "Confira a quantidade e as regiões escolhidas."
	wait_s = 0


func refresh(delta: float) -> void:
	wait_s -= delta
	if wait_s > 0:
		return
	wait_s = 0.5
	var a := world.air_info(cell,true)
	var b := world.air_info(target,false)
	var dew := "%.2f K" % a.dew if a.dew >= 228.15 and a.dew <= 333.15 else "fora da faixa"
	reading.text = ("Ar simulado · A #%d  →  B #%d · altitude %.1f m\n%.2f K · %.1f Pa · %.4f kg/m³\nAltura %.0f m · %.2f t · %.3f TJ\nUR %.2f%% · %.2f g/m³ · %.2f g/kg\nSaturação %.1f Pa · orvalho %s\n") % [
		a.region,b.region,a.altitude,a.kelvin,a.pressure,a.density,a.scale,a.mass/1000,a.energy/1e12,
		a.relative*100,a.absolute*1000,a.specific*1000,a.sat_pa,dew]
	for g in 5:
		var v: Array = a.gases[g]
		reading.text += "%s   %.4f%% · %.2f Pa · %.2f t\n" % [GASES[g],v[1]*100,v[2],v[0]/1000]
	reading.text += "Leste %.2f · sul %.2f kg/s" % [a.east,a.south]
	balance.text = ("B · %.2f K · %.1f Pa · UR %.2f%%\nB · %s %.5f%%\nAtmosfera · %d passos · %.3f ms\nTroca com superfícies %.3f MJ\nTransporte %.2f t · mistura %.2f t\nResíduos globais %.6f kg · %.3f J") % [
		b.kelvin,b.pressure,b.relative*100,GASES[gas.selected],b.gases[gas.selected][1]*100,
		a.steps,a.ms,a.contact/1e6,a.transported/1000,a.mixed/1000,a.mass_error,a.energy_error]
