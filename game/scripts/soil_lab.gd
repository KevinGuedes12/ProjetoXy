extends VBoxContainer

var world: XYWorld
var cell := Vector2i.ZERO
var wait_s := 0.0
var data := Label.new()
var status := Label.new()
var salt := OptionButton.new()
var amount := SpinBox.new()
var element := OptionButton.new()

func setup() -> void:
	for label in [status,data]:
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.add_theme_font_size_override("font_size",14)
	status.modulate = Color("#ffda97")
	add_child(status)
	for x in ["Carbono","Hidrogênio","Oxigênio","Nitrogênio","Fósforo","Enxofre","Potássio","Cálcio","Magnésio","Ferro"]:
		element.add_item(x)
	element.select(3)
	element.item_selected.connect(func(_i: int) -> void: wait_s=0)
	add_child(element)
	add_child(data)
	for x in ["KNO₃","MgSO₄","KH₂PO₄","FeSO₄"]:
		salt.add_item(x)
	var row := HBoxContainer.new()
	add_child(row)
	row.add_child(salt)
	amount.max_value=1e8
	amount.step=0.1
	amount.value=10
	amount.suffix="mol"
	amount.size_flags_horizontal=SIZE_EXPAND_FILL
	row.add_child(amount)
	var button := Button.new()
	button.text="Adicionar"
	button.pressed.connect(apply)
	row.add_child(button)

func set_world(w: XYWorld) -> void:
	world=w
	choose(Vector2i.ZERO)
	status.text="Selecione uma bacia. Os sais são entradas externas."

func apply() -> void:
	var ok := world.soil_add(cell,salt.selected+1,amount.value)
	status.text="Entrada registrada. A dissolução exige água nos poros." if ok else "Confira a quantidade."
	wait_s=0

func choose(point: Vector2i) -> void:
	cell=point
	wait_s=0

func refresh(dt: float) -> void:
	wait_s-=dt
	if wait_s>0:
		return
	wait_s=0.5
	var s := world.soil_info(cell)
	if s.is_empty():
		return
	var e: Array=s.elements[element.selected]
	data.text=("Bacia #%d · %d passos\nMatriz inacessível %.2f mol\nReserva reativa %.4f mol\nDissolvido no solo %.5f mol\nFração disponível %.5f mol\nNa própria água %.2f mol\n\nMassa sem composição %.2f t\nCompactação %.1f%% · porosidade %.1f%%\nPermeabilidade %.3f × 10⁻¹² m²\nÁgua %.2f kg · saturação %.3f%%\npH %s · potencial %.5f\n\nRemovido %.4f kg · em curso %.4f kg\nDepositado %.4f kg\nDrenagem global %.2f t\nLixiviação global %.2f mol\nAportes globais do sal %.3f mol") % [
		s.id,s.steps,e[0],e[1],e[2],e[3],e[4],s.unknown/1000,s.compaction*100,s.porosity*100,s.permeability*1e12,
		s.soil_kg,s.saturation*100,"%.2f" % s.ph if s.ph>=0 else "sem estimativa",s.fertility,
		s.removed,s.moving,s.deposited,s.runoff/1e3,s.leached,s.inputs[salt.selected+1]]
