extends VBoxContainer

const Plot=preload("res://scripts/metabolic_plot.gd")
const REASONS:=["Desligada","Ativa","Falta ","Equilíbrio ou ΔG","pH ou temperatura","Gradiente insuficiente","Sem catalisador"]
const MINT:="#79e9c1"
const GOLD:="#ffc884"
var lab
var plot:=Plot.new()
var presets: OptionButton
var section: OptionButton
var modes: OptionButton
var details: RichTextLabel
var settings: VBoxContainer
var sites: SpinBox
var compare: SpinBox
var peer: BoxContainer
var equip: Button
var link: Button
var switches: Array[CheckBox]=[]
var list: BoxContainer

func setup(parent,kit) -> void:
	lab=parent
	name="Rede"
	add_theme_constant_override("separation",6)
	var row: BoxContainer=kit.stack(self,true)
	presets=kit.choice(row)
	for title in ["Aeróbio","Sem oxigênio","Síntese de componentes","Sem glicose"]: presets.add_item(title)
	kit.button(row,"Criar ensaio",prepare,true)
	section=kit.choice(self)
	for title in ["Metabolismo  ·  Histórico","Fluxos e limites","Configurar vias","Comparar células"]: section.add_item(title)
	section.item_selected.connect(func(_i): lab.refresh())
	add_child(plot)
	peer=kit.stack(self,true)
	kit.text_line(peer,"Comparar com nº",14,lab.DIM)
	compare=kit.number(peer,1,1,1,1)
	compare.value_changed.connect(func(_n): lab.refresh())
	settings=kit.stack(self)
	row=kit.stack(settings,true)
	modes=kit.choice(row)
	for title in ["Energia","Todas","Nenhuma"]: modes.add_item(title)
	kit.button(row,"Marcar",set_group)
	var scroll:=ScrollContainer.new()
	scroll.size_flags_vertical=SIZE_EXPAND_FILL
	settings.size_flags_vertical=SIZE_EXPAND_FILL
	settings.add_child(scroll)
	list=kit.stack(scroll,false,1)
	row=kit.stack(settings,true)
	kit.text_line(row,"Capacidade ×",14,lab.DIM)
	sites=kit.number(row,0,100,.01,1)
	kit.button(row,"Aplicar",apply_net,true)
	equip=kit.button(settings,"Preparar cofatores internos",prepare_pool)
	equip.tooltip_text="Adição experimental de ADP, AMP, NAD⁺ e fosfatos a uma célula sem cofatores. Sem ATP nem glicose."
	link=kit.button(settings,"Conectar à bacia",toggle_source)
	details=kit.readout(self,"Leituras")
	update_mode()

func update_mode() -> void:
	settings.visible=section.selected==2
	details.visible=not settings.visible
	plot.visible=section.selected==0
	peer.visible=section.selected==3

func prepare() -> void:
	lab.command("run",{"amount":0})
	var p: Vector2=lab.location()
	var id: int=lab.command("metabolic",{"key":presets.selected,"x":p.x,"y":p.y})
	if id:
		lab.id=id
		section.select(0)
		lab.refresh()
		lab.load_gates()
	lab.info(id>0,"Ensaio em pausa. Use Iniciar ou +0,25 s e acompanhe ATP, cofatores e fluxos.","Não foi possível abrir o ensaio nesta posição.")

func set_group() -> void:
	for i in switches.size():
		switches[i].button_pressed=modes.selected==1 or (modes.selected==0 and (i<8 or i>=15))

func ensure_controls(d: Dictionary) -> void:
	if not switches.is_empty(): return
	var selection: Array=d.get("path_names",[])
	for title in selection:
		var cb:=CheckBox.new()
		cb.text=title
		cb.add_theme_font_size_override("font_size",14)
		list.add_child(cb)
		switches.append(cb)

func load_config(d: Dictionary) -> void:
	ensure_controls(d)
	sites.value=d.get("capacity",1)
	for i in switches.size(): switches[i].button_pressed=(int(d.get("mask",0)) & (1<<i))!=0

func apply_net() -> void:
	var mask:=0
	for i in switches.size():
		if switches[i].button_pressed: mask|=1<<i
	lab.info(lab.command("network",{"mask":mask,"amount":sites.value})!=0,"Vias aplicadas. A alteração preserva estoques e balanços.","Escolha uma célula intacta ou sob tensão.")

func prepare_pool() -> void:
	lab.info(lab.command("equip")!=0,"Registrados ADP, AMP, NAD⁺ e fosfatos internos. Configure as vias e o transporte.","Use uma célula sem adenilatos ou NAD, antes de conectar a amostra.")

func toggle_source() -> void:
	var d: Dictionary=lab.last
	var on: bool=not d.connected
	var result: int=lab.world.cell_command("open_sample",{"medium":d.medium,"amount":int(on)})
	lab.info(result!=0,"Troca com a bacia ativada." if on else "Amostra isolada para solutos.","A conexão exige uma coleta sem adições ao meio.")

func mm(d: Dictionary,key: int) -> float:
	for x in d.inner:
		if x.id==key: return x.mm
	return 0.

func update_data(d: Dictionary) -> void:
	ensure_controls(d)
	update_mode()
	plot.points=d.get("history",[])
	plot.queue_redraw()
	equip.visible=d.has("state") and not d.get("connected",false)
	link.visible=d.get("source",0)>0 and d.has("state")
	link.text="Isolar amostra" if d.get("connected",false) else "Conectar à bacia"
	link.disabled=d.get("isolated",false)
	link.tooltip_text="Suplementar o meio impede a conexão. Os cofatores internos ficam retidos."
	if not d.has("mask"):
		details.text="[b]Rede metabólica[/b]\n\nCrie um ensaio acima ou use Configurar vias para ativar uma rede na célula selecionada.\n\nOs catalisadores têm capacidade limitada. Os reagentes vêm da célula e do meio."
		return
	var rows:=PackedStringArray()
	if section.selected==0:
		var a:=mm(d,162)
		var b:=mm(d,161)
		var c:=mm(d,160)
		var charge: String="%.3f"%((a+.5*b)/(a+b+c)) if a+b+c>0 else "—"
		var pmf: String="%+.2f mV"%(d.pmf*1000) if d.has("pmf") else "—"
		rows.append("[color=%s][b]ATP %.3f   ADP %.3f   AMP %.3f mM[/b][/color]"%[MINT,a,b,c])
		rows.append("NAD⁺ %.3f    NADH %.3f mM    ·    EC %s"%[mm(d,170),mm(d,171),charge])
		rows.append("Força próton-motriz   %s"%pmf)
		rows.append("pH interno %s   ·   externo %s"%[lab.acidity(d.ph),lab.acidity(d.phout)])
		rows.append("\n[b]Totais   ·   amol[/b]")
		rows.append("ATP formado %.2f    usado %.2f"%[d.made*1e18,(d.spent+d.used)*1e18])
		var flux: Array=d.path_flux
		rows.append("Glicose %.2f    O₂ %.2f   consumidos"%[(flux[0].mol+flux[8].mol)*1e18,flux[3].mol*1e18])
		rows.append("Lactato %.2f    CO₂ %.2f   formados"%[flux[1].mol*1e18,3*flux[2].mol*1e18])
		rows.append("H⁺ líquido para dentro %+.3f"%[d.protons*1e18])
		rows.append("Calor de reação %+.3f pJ"%(d.reaction_heat*1e12))
		if d.connected: rows.append("Bacia %d   ·   %d espécies recebidas, %d devolvidas"%[d.basin,d.imported,d.exported])
	elif section.selected==1:
		rows.append("[b]Último passo   ·   amol/s   ·   ΔG em kJ/mol[/b]")
		if d.state==2: rows.append("[color=%s]Rompida. Últimos fluxos antes da ruptura.[/color]"%GOLD)
		for i in d.path_flux.size():
			var f: Dictionary=d.path_flux[i]
			if not (int(d.mask)&(1<<i)): continue
			var why: String=REASONS[f.stop]
			if f.stop==2: why+=f.limit
			var color: String=MINT if f.stop==1 else GOLD
			var g: String="   ΔG %+.2f"%(f.g*.001) if f.g!=0 else ""
			rows.append("\n[b]%s[/b]    %s%s\n[color=%s]%s[/color]   ·   Σ %s amol"%[d.path_names[i],lab.compact(f.rate*1e18),g,color,why,lab.compact(f.mol*1e18)])
		if not d.mask: rows.append("Todas as vias estão desligadas.")
	elif section.selected==3:
		compare.set_block_signals(true)
		compare.max_value=d.count
		compare.set_block_signals(false)
		var other: Dictionary=lab.world.cell_report(int(compare.value),0,false)
		if not other.has("state"): return
		rows.append("[b]Concentrações   ·   mM[/b]\n[color=%s]Célula %d[/color]   /   [color=%s]Célula %d[/color]\n"%[MINT,d.id,GOLD,int(compare.value)])
		for pair in [["ATP",162],["ADP",161],["AMP",160],["NAD⁺",170],["NADH",171],["Glicose",10],["O₂",3],["Piruvato",190],["Lactato",192],["CO₂",6],["Fosfato",180]]:
			rows.append("%s    [color=%s]%.5f[/color]    /    [color=%s]%.5f[/color]"%[pair[0],MINT,mm(d,pair[1]),GOLD,mm(other,pair[1])])
		rows.append("\npH    %s   /   %s"%[lab.acidity(d.ph),lab.acidity(other.ph)])
		rows.append("Vm    %+.2f   /   %+.2f mV"%[d.voltage*1000,other.voltage*1000])
	details.text="\n".join(rows)
