extends PanelContainer

const MINT := Color("#79e9c1")
const TEXT := Color("#edf5f9")
const DIM := Color("#afc7d4")
const AMBER := Color("#ffc884")
const PANEL := Color("#142633")
const INK := Color("#0c1923")
const EDGE := Color("#324954")
const DEMO := {10:1.0, 161:2.5, 180:2.5, 170:2.5}

var view
var world: XYWorld
var species: Array
var rules: Array
var selected:=0
var elapsed:=0.0
var litres: SpinBox
var kelvin: SpinBox
var ph: SpinBox
var dose: SpinBox
var cat: SpinBox
var origin: SpinBox
var target: SpinBox
var volts: SpinBox
var flow: SpinBox
var vessels: SpinBox
var reagents: OptionButton
var paths: OptionButton
var speed: OptionButton
var tabs:=TabContainer.new()
var equation: Label
var catalyst: Label
var status: Label
var details: Label
var molecule: Label
var conditions: Label
var energy: Label
var run_state: Label
var atp: Label
var message: Label
var data: RichTextLabel
var network: RichTextLabel
var budget: RichTextLabel
var medium: RichTextLabel
var auto_step:=CheckBox.new()
var last: Dictionary={}

func style(bg: Color,border: Color,r:=8,pad:=8) -> StyleBoxFlat:
	var s:=StyleBoxFlat.new()
	s.bg_color=bg
	s.border_color=border
	s.set_border_width_all(1)
	s.set_corner_radius_all(r)
	s.set_content_margin_all(pad)
	return s

func stack(parent: Control,horizontal:=false,gap:=6) -> BoxContainer:
	var box: BoxContainer=HBoxContainer.new() if horizontal else VBoxContainer.new()
	parent.add_child(box)
	box.add_theme_constant_override("separation",gap)
	return box

func text_line(parent: Control,value: String,px:=14,color:=TEXT,expand:=false) -> Label:
	var l:=Label.new()
	l.text=value
	l.add_theme_font_size_override("font_size",px)
	l.add_theme_color_override("font_color",color)
	if expand: l.size_flags_horizontal=SIZE_EXPAND_FILL
	parent.add_child(l)
	return l

func wrapped_label(parent: Control,px:=14,color:=TEXT) -> Label:
	var l:=text_line(parent,"",px,color,true)
	l.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	return l

func button(parent: Control,title: String,action: Callable,main:=false) -> Button:
	var b:=Button.new()
	b.text=title
	b.focus_mode=FOCUS_NONE
	b.add_theme_font_size_override("font_size",14)
	b.add_theme_stylebox_override("normal",style(Color("#225348") if main else Color("#203948"),Color("#408672") if main else EDGE,6,6))
	b.add_theme_stylebox_override("hover",style(Color("#305e62"),MINT,6,6))
	b.add_theme_color_override("font_color",MINT if main else TEXT)
	b.pressed.connect(action)
	parent.add_child(b)
	return b

func number(parent: Control,low: float,high: float,by: float,value: float,width:=80) -> SpinBox:
	var box:=SpinBox.new()
	box.min_value=low
	box.max_value=high
	box.step=by
	box.value=value
	box.custom_minimum_size.x=width
	box.size_flags_horizontal=SIZE_EXPAND_FILL
	box.update_on_text_changed=false
	var line:=box.get_line_edit()
	line.add_theme_font_size_override("font_size",14)
	line.add_theme_stylebox_override("normal",style(INK,EDGE,5,5))
	parent.add_child(box)
	return box

func choice(parent: Control) -> OptionButton:
	var field:=OptionButton.new()
	field.fit_to_longest_item=false
	field.size_flags_horizontal=SIZE_EXPAND_FILL
	field.clip_text=true
	field.add_theme_font_size_override("font_size",14)
	field.add_theme_stylebox_override("normal",style(INK,EDGE,6,7))
	field.get_popup().max_size.y=440
	parent.add_child(field)
	return field

func card(parent: Control,width: int,title: String) -> BoxContainer:
	var panel:=PanelContainer.new()
	panel.add_theme_stylebox_override("panel",style(PANEL,EDGE,10,12))
	panel.custom_minimum_size.x=width
	parent.add_child(panel)
	var body:=stack(panel,false,7)
	text_line(body,title,16,MINT)
	return body

func readout(parent: Control,title: String) -> RichTextLabel:
	var label:=RichTextLabel.new()
	label.name=title
	label.bbcode_enabled=true
	label.selection_enabled=true
	label.size_flags_vertical=SIZE_EXPAND_FILL
	label.add_theme_font_size_override("normal_font_size",14)
	label.add_theme_font_size_override("bold_font_size",14)
	label.add_theme_constant_override("line_separation",4)
	label.add_theme_stylebox_override("normal",style(INK,INK,6,8))
	parent.add_child(label)
	return label

func setup(owner_view) -> void:
	hide()
	view=owner_view
	world=view._world
	species=world.bio_species()
	rules=world.bio_rules()
	name="BioLab"
	add_theme_stylebox_override("panel",style(Color("#0b1823fa"),Color("#53737b"),14,14))
	var body:=stack(self,false,10)
	var header:=stack(body,true,10)
	text_line(header,"Laboratório bioquímico",23,TEXT,true)
	run_state=text_line(header,"",14,MINT)
	speed=choice(header)
	speed.custom_minimum_size.x=85
	speed.size_flags_horizontal=SIZE_SHRINK_BEGIN
	for rate in [1,2,4,10,50,100]: speed.add_item("%d×"%rate,rate)
	speed.item_selected.connect(func(_i): world.lab_speed(speed.get_selected_id()))
	speed.tooltip_text="Velocidade do relógio do mundo"
	button(header,"Iniciar rede",play,true)
	button(header,"Pausar",pause)
	button(header,"Fechar",func(): view.dock.open("bio"))
	var cols:=stack(body,true,10)
	cols.size_flags_vertical=SIZE_EXPAND_FILL
	build_stock(card(cols,309,"01    Compartimento"))
	build_reactions(card(cols,352,"02    Reações"))
	var monitor:=card(cols,348,"03    Monitor")
	monitor.get_parent().size_flags_horizontal=SIZE_EXPAND_FILL
	conditions=text_line(monitor,"",14,DIM)
	atp=wrapped_label(monitor,15,MINT)
	energy=wrapped_label(monitor,14,TEXT)
	tabs.size_flags_vertical=SIZE_EXPAND_FILL
	tabs.add_theme_stylebox_override("panel",style(INK,INK,6,2))
	tabs.get_tab_bar().add_theme_font_size_override("font_size",13)
	monitor.add_child(tabs)
	data=readout(tabs,"Inventário")
	budget=readout(tabs,"Balanço")
	medium=readout(tabs,"Ambiente")
	tabs.tab_changed.connect(func(_i): refresh())
	var foot:=stack(body,true)
	message=text_line(foot,"",13,AMBER,true)
	message.clip_text=true
	text_line(foot,"Esc   ·   Salvar ou carregar com o mundo",13,DIM)
	get_viewport().size_changed.connect(arrange)

func build_stock(col: Control) -> void:
	var row:=stack(col,true)
	text_line(row,"Frasco nº",14,DIM)
	vessels=number(row,0,0,1,0)
	vessels.value_changed.connect(func(n): selected=int(n); refresh(); load_channel())
	button(row,"Criar",create_vessel,true)
	var units:=stack(col,true)
	for title in ["Volume (L)","T (K)","pH inicial"]: text_line(units,title,13,DIM,true)
	row=stack(col,true)
	litres=number(row,.001,1000,.001,1)
	kelvin=number(row,273.15,323.15,.01,298.15)
	ph=number(row,3,11,.01,7)
	button(col,"Novo ensaio  ·  Glicólise + fermentação",demo).tooltip_text="Cria 1 L com glicose, ADP, Pi e NAD⁺, mais dois catalisadores. Inicia em pausa."
	text_line(col,"Reagente",15,MINT)
	reagents=choice(col)
	for m in species: reagents.add_item("%s   ·   %s"%[m.name,m.formula],m.id)
	reagents.select(reagents.get_item_index(162))
	reagents.item_selected.connect(func(_i): describe())
	molecule=wrapped_label(col,13,DIM)
	row=stack(col,true)
	dose=number(row,.001,100000,.001,1,90)
	text_line(row,"mmol",13,DIM)
	button(row,"Adicionar",add_reagent,true)
	row=stack(col,true)
	text_line(row,"Química nº",13,DIM)
	origin=number(row,1,100000,1,1)
	button(row,"Importar",import_solute).tooltip_text="Retira a dose do laboratório de química. Selecione um soluto compatível, como O₂."
	text_line(col,"Transporte seletivo",15,MINT)
	row=stack(col,true)
	for title in ["Destino nº","mL/s","ΔV (mV)"]: text_line(row,title,13,DIM,true)
	row=stack(col,true)
	target=number(row,1,100000,1,2)
	flow=number(row,0,1000,.1,10)
	volts=number(row,-250,250,1,0)
	row=stack(col,true)
	button(row,"Ligar frascos",link).tooltip_text="Apenas o reagente selecionado atravessa. Use fluxo zero para remover."
	button(row,"Enviar amostra",deposit).tooltip_text="Debita a dose acima para a bacia selecionada no mapa. Consulte Ambiente."
	describe()

func build_reactions(col: Control) -> void:
	paths=choice(col)
	for r in rules: paths.add_item(r.name,r.id)
	paths.item_selected.connect(func(_i): refresh(); load_channel())
	equation=wrapped_label(col,15,TEXT)
	details=wrapped_label(col,13,DIM)
	catalyst=wrapped_label(col,14,MINT)
	var row:=stack(col,true)
	cat=number(row,0,10000,.01,1)
	text_line(row,"µmol",13,DIM)
	auto_step.text="Na rede"
	auto_step.button_pressed=true
	auto_step.add_theme_font_size_override("font_size",14)
	row.add_child(auto_step)
	button(row,"Aplicar",configure,true)
	status=wrapped_label(col,14,AMBER)
	button(col,"Executar só esta reação  ·  0,25 s",single).tooltip_text="Aplica o catalisador e executa uma única etapa local com a rede em pausa."
	text_line(col,"Vias configuradas",15,MINT)
	network=readout(col,"Rede")

func describe() -> void:
	var m: Dictionary=species[reagents.selected]
	molecule.text="%s  ·  %.3f g/mol  ·  z = %d"%[m.group,m.mass,m.charge]
	molecule.tooltip_text="ΔfH° %.3f kJ/mol (%s)"%[m.formation,m.phase] if m.has("formation") else "ΔfH° desconhecida no catálogo."
	if m.solubility>0: molecule.tooltip_text+="\nLimite de dissolução estimado %s mol/L"%String.num_scientific(m.solubility)

func arrange() -> void:
	if not visible: return
	var area:=get_viewport_rect().size
	var height: float=view.dock.position.y-22
	size=Vector2(1080,600).max(get_combined_minimum_size())
	var f:=minf(1,minf((area.x-24)/size.x,height/size.y))
	scale=Vector2.ONE*f
	position=Vector2((area.x-size.x*f)/2,(height-size.y*f)/2+10).round()

func open() -> void:
	if view._info.is_empty(): return
	show()
	move_to_front()
	selected=1
	message.text="Crie um frasco ou abra o ensaio controlado. Os estoques naturais ficam separados."
	var c:=world.lab_clock()
	speed.select(maxi(0,speed.get_item_index(c.get("rate",1))))
	refresh()
	load_channel()
	arrange()
	arrange.call_deferred()

func _process(delta: float) -> void:
	if not visible: return
	elapsed+=delta
	if elapsed>.25:
		elapsed=0
		refresh()

func command(action: String,key:=0,n:=0.0,aux:=0.0,other:=0) -> bool:
	return world.bio_command(action,selected,key,n,aux,other,view._clicked_cell)

func feedback(ok: bool,yes: String,no: String) -> void:
	message.text=yes if ok else no
	message.add_theme_color_override("font_color",MINT if ok else AMBER)
	refresh()

func create_vessel() -> void:
	selected=world.bio_create(litres.value,kelvin.value,ph.value)
	feedback(selected>0,"Frasco criado com água e tampão. Adicione reagentes.","Não foi possível criar o frasco.")
	load_channel()

func add_reagent() -> void:
	feedback(command("add",reagents.get_selected_id(),dose.value*.001),"Reagente adicionado ao frasco.","Confira o frasco, a dose e a faixa de pH.")

func import_solute() -> void:
	feedback(command("import",reagents.get_selected_id(),dose.value*.001,0,int(origin.value)),"Dose retirada da química com seu calor sensível.","Confira o reservatório da química, o soluto e a dose.")

func configure() -> void:
	feedback(command("configure",paths.get_selected_id(),cat.value*1e-6,float(auto_step.button_pressed)),"Catalisador e participação na rede atualizados.","Crie um frasco primeiro.")

func load_channel() -> void:
	cat.value=1
	auto_step.button_pressed=true
	for c in last.get("network",[]):
		if c.id==paths.get_selected_id():
			cat.value=c.cat*1e6
			auto_step.button_pressed=c.enabled

func single() -> void:
	command("run")
	configure()
	feedback(command("step",paths.get_selected_id()),"Uma etapa local concluída. A rede segue pausada.","Etapa bloqueada. Confira o diagnóstico da reação.")

func play() -> void:
	refresh()
	if selected==0 or (last.active==0 and last.connections==0 and last.samples==0):
		message.text="Aplique um catalisador com “Na rede” marcado ou configure um transporte."
		return
	command("run",0,1)
	world.lab_speed(speed.get_selected_id())
	world.lab_control("start")
	feedback(true,"Rede iniciada no relógio do mundo.","")

func pause() -> void:
	command("run")
	feedback(true,"Laboratório pausado. O relógio do mundo tem controle próprio.","")

func demo() -> void:
	command("run")
	selected=world.bio_create(1,298.15,7)
	if selected<=0: return
	for code in DEMO: command("add",code,DEMO[code]*.001)
	command("configure",3,1e-6,1)
	command("configure",4,1.5e-6,1)
	paths.select(paths.get_item_index(3))
	reagents.select(reagents.get_item_index(10))
	describe()
	feedback(true,"Ensaio sem O₂ preparado. Inicie a rede para acompanhar a produção de ATP e lactato.","")
	load_channel()

func link() -> void:
	feedback(command("membrane",reagents.get_selected_id(),flow.value*.001,volts.value*.001,int(target.value)),"Permeabilidade atualizada. Confira a aba Ambiente.","Use frascos distintos e um soluto. Água e tampão são fixos.")
	tabs.current_tab=2

func deposit() -> void:
	feedback(command("deposit",reagents.get_selected_id(),dose.value*.001),"Dose transferida para o ensaio da bacia.","Selecione um local no mapa e confira o estoque do composto.")
	tabs.current_tab=2

func refresh() -> void:
	if not visible: return
	var r: Dictionary=rules[paths.selected]
	equation.text=r.equation
	details.text="ΔG°′ %.1f   ·   ΔH %.1f   ·   Ea %.1f  kJ/mol"%[r.g7,r.h,r.ea]
	catalyst.text=r.catalyst
	last=world.bio_report(selected,r.id,view._clicked_cell,tabs.current_tab==1)
	if last.is_empty(): return
	var count:=int(last.count)
	vessels.max_value=count
	vessels.min_value=mini(1,count)
	selected=clampi(selected,mini(1,count),count)
	vessels.set_value_no_signal(selected)
	var running: bool=last.running and world.lab_clock().state=="running"
	run_state.text="%s   ·   %.2f s"%["Em curso" if running else "Pausa",last.elapsed]
	if not last.has("stock"):
		conditions.text="Nenhum frasco selecionado"
		status.text="Aguardando reagentes e catalisador."
		network.text="Use Aplicar para incluir uma via."
		data.text="Adicione reagentes para ver as quantidades e concentrações."
		energy.text="Energia e calor serão medidos aqui."
		atp.text="ATP   ·   —"
		medium.text="Sem amostras."
		budget.text="Sem inventário."
		return
	status.text=("%s  ·  %s"%[last.reason,last.limiting] if last.reason=="Falta reagente" else last.reason) if last.reason else "Viável   ·   limitante: %s"%last.limiting
	status.add_theme_color_override("font_color",AMBER if last.reason else MINT)
	conditions.text="%.3f L   ·   %.3f K   ·   pH %.3f"%[last.litres,last.kelvin,last.ph]
	atp.text="ATP   +%.2f  /  −%.2f µmol"%[last.produced*1e6,last.used*1e6]
	var g: String="%.2f kJ/mol"%last.gibbs if last.defined else "indefinida"
	energy.text="ΔG   %s    ·    %.3f µmol/s\nCalor do frasco   %+.5f J"%[g,last.rate*1e6,last.heat]
	var lines: PackedStringArray=[]
	for c in last.network:
		lines.append("[b]%s[/b]\n[color=#abccd6]%s   ·   %.2f µmol de sítios   ·   ξ %.2f µmol[/color]"%[c.name,"Rede" if c.enabled else "Manual",c.cat*1e6,c.extent*1e6])
	network.text="\n\n".join(lines) if lines else "Use Aplicar para configurar a via."
	if tabs.current_tab==0:
		lines.clear()
		for a in last.stock:
			if a.id==1 or a.id==13: continue
			lines.append("[b]%s[/b]\n[color=#a9c9d7]%.4f mmol   ·   %.4f mmol/L[/color]"%[a.name,a.mol*1000,a.mol*1000/last.litres])
		for a in last.stock:
			if a.id in [1,13]: lines.append("[color=#8eacbd]%s   %.5f mol[/color]"%["Água" if a.id==1 else "H⁺ do tampão",a.mol])
		data.text="\n".join(lines)
	elif tabs.current_tab==1:
		lines=PackedStringArray(["[b]Todos os frascos e amostras[/b]","%s   ·   %.6f kg"%["Conservado" if last.valid else "Rever balanço",last.kg],"Carga explícita   %.4f C"%last.charge,"\n[b]Resíduos[/b]"])
		for k in last.errors: lines.append("%s    %s mol"%[k,String.num_scientific(last.errors[k])])
		lines.append("Espécies    %s mol"%String.num_scientific(last.species_error))
		lines.append("Carga    %s C\nMassa    %s kg\nEnergia    %s J"%[String.num_scientific(last.charge_error),String.num_scientific(last.mass_error),String.num_scientific(last.energy_error)])
		lines.append("Trabalho contra o campo    %s J"%String.num_scientific(last.field_work))
		budget.text="\n".join(lines)
	else:
		lines=PackedStringArray(["[b]Membranas seletivas[/b]"])
		for m in last.links:
			lines.append("%s   ·   %d → %d\n%.4f / %.4f mM  ·  Δμ %.3f kJ/mol"%[m.name,m.a,m.b,m.ca*1000,m.cb*1000,m.potential*.001])
		if last.links.is_empty(): lines.append("Crie dois frascos e ligue um soluto.")
		lines.append("\n[b]Amostra na bacia %d[/b]"%last.basin if last.basin>=0 else "\nSelecione uma célula no mapa antes de enviar a amostra.")
		for item in last.site:
			lines.append("%s\n%.3f / %.3f / %.3f µmol"%[item.name,item.mol*1e6,item.solid*1e6,item.adsorbed*1e6])
		if not last.site.is_empty(): lines.append("Dissolvido / sólido / adsorvido")
		lines.append("\nInventário separado do mundo natural.")
		medium.text="\n".join(lines)
