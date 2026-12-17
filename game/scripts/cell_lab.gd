extends PanelContainer
const MINT:=Color("#79e9c1")
const DIM:=Color("#aec7d6")
const WARN:=Color("#ffc884")
const INK:=Color("#0b1926")
const TYPES:=["Bancada controlada","Coleta de superfície","Coleta dos poros"]
const STATES:=["Intacta","Comprometida","Rompida"]
const CAUSES:=["","Excesso de tensão","Choque térmico","Acidez ou alcalinidade","Perda de lipídios","Colapso por desidratação"]
const ROUTES:=["Difusão simples · ureia","Facilitada · glicose","Canal de Na⁺","Bomba de Na⁺ por ATP","Cotransporte Na⁺ + glicose"]
const Scope=preload("res://scripts/cell_scope.gd")
const Markers=preload("res://scripts/cell_markers.gd")
var view
var ui
var world: XYWorld
var scope:=Scope.new()
var markers:=Markers.new()
var source: OptionButton
var speed: OptionButton
var solute: OptionButton
var dose: SpinBox
var bath: SpinBox
var chosen: SpinBox
var radius: SpinBox
var salt: SpinBox
var temp: SpinBox
var external: SpinBox
var bath_size: SpinBox
var bath_k: SpinBox
var abundance: SpinBox
var outside:=CheckBox.new()
var gates: Array[CheckBox]=[]
var time_label: Label
var notice: Label
var where: Label
var state: Label
var physics: Label
var chemistry: Label
var flows: RichTextLabel
var inventory: RichTextLabel
var balance: RichTextLabel
var tabs:=TabContainer.new()
var metabolic:=preload("res://scripts/metabolic_panel.gd").new()
var last: Dictionary={}
var id:=0
var medium:=0
var timer:=0.0

func setup(parent) -> void:
	hide()
	name="CellLab"
	view=parent
	world=view._world
	ui=view.bio
	markers.view=view
	markers.z_index=20
	view.add_child(markers)
	add_theme_stylebox_override("panel",ui.style(Color("#0b1823fa"),Color("#53737b"),14,14))
	var body: BoxContainer=ui.stack(self,false,10)
	var header: BoxContainer=ui.stack(body,true,9)
	ui.text_line(header,"Laboratório celular",23,Color.WHITE,true)
	time_label=ui.text_line(header,"",14,MINT)
	speed=ui.choice(header)
	speed.custom_minimum_size.x=80
	speed.size_flags_horizontal=SIZE_SHRINK_BEGIN
	for rate in [1,2,4,10,50,100]: speed.add_item("%d×"%rate,rate)
	speed.item_selected.connect(func(_i): world.lab_speed(speed.get_selected_id()))
	speed.tooltip_text="Multiplicador da escala temporal do universo"
	ui.button(header,"Iniciar",play,true)
	ui.button(header,"Pausar",pause)
	ui.button(header,"+0,25 s",single).tooltip_text="Um passo local em todos os meios, mantendo o laboratório em pausa."
	ui.button(header,"Fechar",func(): view.dock.open("cells"))
	var columns: BoxContainer=ui.stack(body,true,10)
	columns.size_flags_vertical=SIZE_EXPAND_FILL
	build_creation(ui.card(columns,314,"01    Preparação"))
	var center: BoxContainer=ui.card(columns,340,"02    Microscópio")
	var select: BoxContainer=ui.stack(center,true)
	ui.text_line(select,"Célula nº",14,DIM)
	chosen=ui.number(select,0,0,1,0,70)
	chosen.value_changed.connect(func(n): id=int(n); refresh(); load_gates())
	state=ui.text_line(select,"",14,MINT)
	center.add_child(scope)
	physics=ui.wrapped_label(center,14)
	chemistry=ui.wrapped_label(center,14,MINT)
	var col: BoxContainer=ui.card(columns,363,"03    Dinâmica")
	col.get_parent().size_flags_horizontal=SIZE_EXPAND_FILL
	tabs.size_flags_vertical=SIZE_EXPAND_FILL
	tabs.add_theme_stylebox_override("panel",ui.style(INK,INK,6,7))
	tabs.get_tab_bar().add_theme_font_size_override("font_size",14)
	col.add_child(tabs)
	var transport: BoxContainer=ui.stack(tabs,false,3)
	transport.name="Transporte"
	for title in ROUTES:
		var g:=CheckBox.new()
		g.text=title
		g.add_theme_font_size_override("font_size",14)
		transport.add_child(g)
		gates.append(g)
	var row: BoxContainer=ui.stack(transport,true)
	ui.text_line(row,"Capacidade ×",13,DIM)
	abundance=ui.number(row,0,100,.01,1)
	ui.button(row,"Aplicar",configure,true)
	flows=ui.readout(transport,"Fluxos")
	var materials: BoxContainer=ui.stack(tabs)
	materials.name="Matéria"
	solute=ui.choice(materials)
	for sp in ui.species:
		if sp.id!=1: solute.add_item("%s  ·  %s"%[sp.name,sp.formula],sp.id)
	solute.select(solute.get_item_index(162))
	row=ui.stack(materials,true)
	dose=ui.number(row,.001,1000000,.001,50)
	ui.text_line(row,"amol",14,DIM)
	outside.text="No meio"
	outside.add_theme_font_size_override("font_size",13)
	row.add_child(outside)
	ui.button(row,"Adicionar",add_material,true)
	ui.button(materials,"Incorporar dose de DPPC à membrana",grow).tooltip_text="Debita DPPC disponível no citoplasma. Não cria lipídios."
	inventory=ui.readout(materials,"Composição")
	balance=ui.readout(tabs,"Balanço")
	tabs.add_child(metabolic)
	metabolic.setup(self,ui)
	tabs.tab_changed.connect(func(_i): refresh())
	var footer: BoxContainer=ui.stack(body,true)
	notice=ui.text_line(footer,"",13,DIM,true)
	notice.clip_text=true
	ui.text_line(footer,"Esc   ·   Salvar ou carregar o universo",13,DIM)
	get_viewport().size_changed.connect(arrange)

func build_creation(col: Control) -> void:
	source=ui.choice(col)
	for item in TYPES: source.add_item(item)
	source.item_selected.connect(func(_i): source_changed())
	where=ui.wrapped_label(col,13,DIM)
	fields(col,["Meio nº","NaCl (mM)","T (K)"])
	var row: BoxContainer=ui.stack(col,true)
	bath=ui.number(row,0,0,1,0,73)
	bath.value_changed.connect(func(n): medium=int(n))
	external=ui.number(row,0,500,.1,50)
	bath_k=ui.number(row,273.15,350,.01,298.15)
	row=ui.stack(col,true)
	bath_size=ui.number(row,.01,1000000,.01,50)
	ui.text_line(row,"pL",13,DIM)
	ui.button(row,"Novo meio",new_medium,true)
	ui.button(row,"Aplicar T",set_temperature)
	ui.text_line(col,"Citoplasma e bicamada",15,MINT)
	fields(col,["Raio (µm)","NaCl (mM)","T (K)"])
	row=ui.stack(col,true)
	radius=ui.number(row,.2,100,.1,5)
	salt=ui.number(row,0,500,.1,50)
	temp=ui.number(row,273.15,350,.01,298.15)
	row=ui.stack(col,true)
	ui.button(row,"Criar célula",create,true)
	ui.button(row,"Mover para o meio",move_cell)
	ui.text_line(col,"Ensaios controlados",15,MINT)
	ui.button(col,"Gradiente de Na⁺ e ATP",demo.bind(0))
	ui.button(col,"Inchaço e ruptura",demo.bind(1))
	ui.button(col,"Competição por glicose",demo.bind(2))

func fields(col: Control,labels: Array) -> void:
	var row: BoxContainer=ui.stack(col,true)
	for title in labels: ui.text_line(row,title,13,DIM,true)

func source_changed() -> void:
	bath_size.editable=source.selected==0
	external.editable=source.selected==0
	site_label()

func site_label() -> void:
	var p:=location()
	where.text="Posição  %.2f, %.2f m"%[p.x,p.y]
	if source.selected>0: where.text+="   ·   100 µL"

func location() -> Vector2:
	var pos: Vector2=view._camera.position
	if view._clicked_cell.x>=0: pos=Vector2(view._clicked_cell)+Vector2(.5,.5)
	return pos*float(view._info.metres_per_cell)

func arrange() -> void:
	if not visible: return
	var dims:=get_viewport_rect().size
	var height: float=view.dock.position.y-22
	size=Vector2(1080,600).max(get_combined_minimum_size())
	var f:=minf(1,minf((dims.x-24)/size.x,height/size.y))
	scale=Vector2.ONE*f
	position=Vector2((dims.x-size.x*f)/2,(height-size.y*f)/2+10).round()

func reset_world() -> void:
	hide()
	last={}
	id=0
	medium=0
	markers.points.clear()
	markers.timer=0
	markers.enabled=world.cell_report(0,0,false).get("count",0)>0
	markers.queue_redraw()

func open() -> void:
	if view._info.is_empty(): return
	show()
	move_to_front()
	var summary:=world.cell_report(0,0,false)
	if id==0 and summary.get("count",0)>0: id=1
	if medium==0 and summary.get("baths",0)>0: medium=1
	speed.select(maxi(0,speed.get_item_index(world.lab_clock().get("rate",1))))
	notice.text="Abra Rede para experimentar o metabolismo. Para coletas de 100 µL, escolha primeiro um ponto do mapa."
	refresh()
	load_gates()
	arrange()
	arrange.call_deferred()

func _process(delta: float) -> void:
	if not visible: return
	timer+=delta
	if timer>.25:
		timer=0
		refresh()

func command(action: String,args: Dictionary={}) -> int:
	args.id=id
	args.medium=medium
	return world.cell_command(action,args)

func info(ok: bool,yes: String,no: String) -> void:
	notice.text=yes if ok else no
	notice.add_theme_color_override("font_color",MINT if ok else WARN)
	refresh()
	markers.timer=0

func new_medium() -> void:
	var p:=location()
	var mode:=source.selected
	var result:=command("bath" if mode==0 else "sample",{"x":p.x,"y":p.y,"salt":external.value,"k":bath_k.value,"amount":bath_size.value if mode==0 else .0001,"pores":mode==2})
	if result>0: medium=result
	info(result>0,"Meio %d criado. Use Criar célula ou Mover para o meio."%medium,"Amostra indisponível. Selecione um local com água líquida suficiente.")

func create() -> void:
	var result:=command("create",{"amount":radius.value,"salt":salt.value,"k":temp.value})
	if result>0: id=result
	info(result>0,"Célula %d criada com água, sal e DPPC de origem experimental."%id,"Crie ou selecione um meio antes de inserir a célula.")
	load_gates()

func move_cell() -> void:
	var p:=location()
	info(command("move",{"x":p.x,"y":p.y})!=0,"Posição e meio atualizados.","Use o local da coleta do meio de destino ou uma bancada livre.")

func set_temperature() -> void:
	info(command("temp",{"k":bath_k.value})!=0,"Calor externo contabilizado no meio %d."%medium,"Selecione um meio.")

func configure() -> void:
	var mask:=0
	for i in gates.size():
		if gates[i].button_pressed: mask|=1<<i
	info(command("config",{"key":mask,"amount":abundance.value})!=0,"Transportadores externos aplicados. A osmose independe dos canais.","Selecione uma célula com membrana.")

func load_gates() -> void:
	metabolic.load_config(last)
	for i in gates.size(): gates[i].button_pressed=(int(last.get("routes",0)) & (1<<i))!=0
	abundance.value=last.get("abundance",1)
	if last.has("medium"):
		medium=last.medium
		bath.set_value_no_signal(medium)

func add_material() -> void:
	info(command("dose",{"key":solute.get_selected_id(),"amount":dose.value*1e-18,"outside":outside.button_pressed})!=0,"Adição externa registrada, com contraíons quando necessários.","Confira a dose (até 1 mol/L). Isole a coleta antes de adicionar reagentes.")

func grow() -> void:
	info(command("lipid",{"amount":dose.value*1e-18})!=0,"DPPC intracelular incorporado.","Adicione DPPC ao citoplasma antes de incorporar a mesma dose.")

func demo(kind: int) -> void:
	command("run",{"amount":0})
	source.select(0)
	source_changed()
	bath_size.value=50 if kind!=2 else 1
	salt.value=100 if kind==1 else 50
	external.value=0 if kind==1 else (55 if kind==0 else 50)
	temp.value=298.15
	bath_k.value=298.15
	radius.value=5
	new_medium()
	create()
	if kind==0:
		for key in [162,180,186]: command("dose",{"key":key,"amount":2.e-16})
		command("config",{"key":12,"amount":.15})
	elif kind==2:
		command("dose",{"key":10,"amount":1.e-16,"outside":true})
		command("config",{"key":2,"amount":1})
		create()
		command("config",{"key":2,"amount":1})
	tabs.current_tab=0 if kind==0 else 1
	refresh()
	load_gates()
	info(true,"Ensaio preparado em pausa. Use +0,25 s para medir um passo ou Iniciar para acompanhar o relógio.","")

func play() -> void:
	if not id: return
	command("run",{"amount":1})
	world.lab_speed(speed.get_selected_id())
	world.lab_control("start")
	info(true,"Ensaio ativo no relógio do mundo.","")

func pause() -> void:
	command("run",{"amount":0})
	info(true,"Laboratório celular pausado. O relógio do mundo tem controle próprio.","")

func single() -> void:
	info(command("step")!=0,"Passo local de 0,25 s concluído nos meios experimentais.","Crie uma célula primeiro.")

func compact(n: float) -> String:
	if n==0: return "0"
	if absf(n)>=.001 and absf(n)<10000: return String.num(n,5)
	var power:=floori(log(absf(n))/log(10.))
	return "%.3fe%d"%[n/pow(10,power),power]

func sodium_potential(report: Dictionary) -> String:
	for inventory_side in [report.inner,report.outer]:
		var present:=false
		for item in inventory_side:
			if item.id==15 and item.mm>1.e-12: present=true
		if not present: return "indefinido"
	return "%+.3f mV"%(report.nernst*1e3)

func acidity(ph: float) -> String:
	return "%.3f"%ph if ph>=0 else "fora da faixa"

func refresh() -> void:
	if not visible: return
	last=world.cell_report(id,medium,tabs.current_tab==2)
	if last.is_empty(): return
	site_label()
	var active: bool=last.running and world.lab_clock().state=="running"
	time_label.text="%s   ·   %.2f s"%["Ativo" if active else "Pausa",last.elapsed]
	for item in [[chosen,last.count,id],[bath,last.baths,medium]]:
		var control: SpinBox=item[0]
		control.set_block_signals(true)
		control.max_value=item[1]
		control.min_value=mini(1,item[1])
		control.set_value_no_signal(item[2])
		control.set_block_signals(false)
	markers.enabled=last.count>0
	last.id=id
	scope.sample=last
	scope.queue_redraw()
	if tabs.current_tab==3: metabolic.update_data(last)
	if not last.has("state"):
		state.text="—"
		physics.text="Escolha um ensaio ou crie um meio e uma célula."
		chemistry.text="Os indicadores virão do estado simulado."
		for box in [flows,inventory,balance]: box.text="Aguardando a primeira célula."
		return
	var d=last
	var broken: bool=d.state==2
	state.text=STATES[d.state]
	state.add_theme_color_override("font_color",MINT if d.state==0 else WARN)
	physics.text="Meio %d   ·   %s   ·   %d cél."%[d.medium,TYPES[d.source],d.occupants]
	if broken:
		physics.text+="\n%s   ·   passo %d"%[CAUSES[d.cause],d.broken]
		chemistry.text="O conteúdo e a bicamada estão no meio externo."
	else:
		physics.text+="\nRaio %.3f µm    ·    Volume %.4f pL\n%.3f pg    ·    %.2f kg/m³\n%.3f K    ·    pH %s    ·    %.3f kPa"%[d.r*1e6,d.v*1e15,d.kg*1e15,d.density,d.k,acidity(d.ph),d.pressure*.001]
		chemistry.text="Vm %+.3f mV   ·   E(Na⁺) %s\nATP %.2f amol   ·   Bomba %.2f amol"%[d.voltage*1e3,sodium_potential(d),d.atp*1e18,d.used*1e18]
	if tabs.current_tab==0:
		flows.text=("[b]Último passo   ·   + entrada[/b]\nÁgua  %+.4f fL   ·   Calor  %+.3f pJ\nUreia  %+.3f amol\nGlicose facilitada  %+.3f amol\nNa⁺ pelo canal  %+.3f amol\nNa⁺ bombeado para fora  %.3f amol\nNa⁺ + glicose  %+.3f amol\n\n[b]Bicamada de DPPC[/b]\nÁrea  %.2f / %.2f µm²  (esfera / livre)\nTensão  %.4f mN/m   ·   %.3f nm\nΔπ  %+.3f kPa\nIncorporado  %.3f amol\nDegradado  %.3f amol"%[d.water*1e18,d.heat*1e12,d.urea*1e18,d.facilitated*1e18,d.ion*1e18,d.primary*1e18,d.secondary*1e18,d.area*1e12,d.rest*1e12,d.tension*1e3,d.thickness*1e9,d.osm*.001,d.grown*1e18,d.degraded*1e18])
	elif tabs.current_tab==1:
		var lines:=PackedStringArray(["[b]Citoplasma   ·   %.3f mOsm/L[/b]"%d.osm_in])
		for item in d.inner: lines.append("%s   %s amol   ·   %s mM"%[item.name,compact(item.n*1e18),compact(item.mm)])
		lines.append("\n[b]Meio %d   ·   %.3f mOsm/L[/b]\n%.3f K   ·   pH %s   ·   %s pL"%[d.medium,d.osm_out,d.kout,acidity(d.phout),compact(d.vout*1e15)])
		for item in d.outer: lines.append("%s   %s amol   ·   %s mM"%[item.name,compact(item.n*1e18),compact(item.mm)])
		inventory.text="\n".join(lines)
	elif tabs.current_tab==2:
		balance.text=("[b]Célula %d    ·    %.3f, %.3f m[/b]\nCapacitância   %.4f pF\nCarga separada   %s C\nCarga do volume   %s C\nEnergia elétrica   %s J\nEnergia elástica   %s J\nTrabalho elétrico   %s J\nDissipação estimada   %s J\n\n[b]Meio %d[/b]\nColeta   %s kg   ·   Troca térmica  %s J\n\n[b]Todos os meios   ·   %s[/b]\nMassa   %s kg\nEntrada de energia   %s J\nSensível   %s J\nEntalpia de reação   %s J\nArmazenado   %s J\n\n[b]Resíduos[/b]\nEnergia   %s J\nMassa   %s kg\nElementos   %s mol\nEspécies   %s mol\nCarga   %s C"%[id,d.x,d.y,d.cap*1e12,compact(d.q),compact(d.bulk),compact(d.electric),compact(d.elastic),compact(d.work),compact(d.dissipated),d.medium,compact(d.sample_kg),compact(d.injected),"Conservado" if d.valid else "Verificar",compact(d.total),compact(d.input_j),compact(d.thermal),compact(d.reaction),compact(d.stored),compact(d.res_energy),compact(d.res_mass),compact(d.res_atoms),compact(d.res_species),compact(d.res_charge)])
