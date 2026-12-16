extends BoxContainer

const MINT:=Color("#7aebc0")
const LIGHT:=Color("#edf7f4")
const MUTED:=Color("#a3bbb8")
const STATUS:=["Com margem","Consumo moderado","Atenção ao desempenho","Risco de esgotamento","Dados insuficientes"]
const COLORS:=[MINT,Color("#ebd378"),Color("#ffac65"),Color("#ff776e"),Color("#a7b6bc")]
const SIZES:=[256,512,1024,2048,4096]
const DEPTHS:=[20,50,100,250,500,1000,2500,5000]
var menu
var limits: Dictionary
var title:=LineEdit.new()
var seed:=LineEdit.new()
var width:=LineEdit.new()
var length:=LineEdit.new()
var depth:=LineEdit.new()
var base:=LineEdit.new()
var description:=LineEdit.new()
var sizes:=OptionButton.new()
var depths:=OptionButton.new()
var square:=CheckButton.new()
var create:=Button.new()
var cancel:=Button.new()
var details:=VBoxContainer.new()
var warning:=Label.new()
var fields:={}
var meters:={}
var values:={}
var elapsed:=0.0
var dimensions:=Vector2i.ZERO

func box(bg: Color,edge: Color,margin:=10) -> StyleBoxFlat:
	var s:=StyleBoxFlat.new()
	s.bg_color=bg
	s.border_color=edge
	s.set_border_width_all(1)
	s.set_corner_radius_all(7)
	s.content_margin_left=margin
	s.content_margin_right=margin
	s.content_margin_top=7
	s.content_margin_bottom=7
	return s

func label(p: Control,txt: String,pt:=14,color:=MUTED) -> Label:
	var l:=Label.new()
	l.text=txt
	l.add_theme_font_size_override("font_size",pt)
	l.add_theme_color_override("font_color",color)
	p.add_child(l)
	return l

func row(p: Control) -> HBoxContainer:
	var h:=HBoxContainer.new()
	h.add_theme_constant_override("separation",10)
	p.add_child(h)
	return h

func expand(c: Control) -> void:
	c.size_flags_horizontal=Control.SIZE_EXPAND_FILL

func place(p: Control,c: Control) -> void:
	expand(c)
	c.custom_minimum_size.y=37
	c.add_theme_font_size_override("font_size",15)
	var bg:=Color("#132223")
	c.add_theme_stylebox_override("normal",box(bg,Color("#395453")))
	c.add_theme_stylebox_override("focus",box(Color.TRANSPARENT,MINT))
	if c is Button:
		c.add_theme_stylebox_override("hover",box(Color("#284844"),MINT))
		c.add_theme_stylebox_override("pressed",box(Color("#305950"),MINT))
	p.add_child(c)

func input(p: Control,text: String,line: LineEdit,value: String) -> void:
	var group:=VBoxContainer.new()
	expand(group)
	p.add_child(group)
	label(group,text)
	line.text=value
	line.add_theme_constant_override("minimum_character_width",3)
	place(group,line)

func metric(p: Control,key: String,txt: String,hint: String="",bar:=false) -> void:
	var h:=row(p)
	var k:=label(h,txt)
	expand(k)
	fields[key]=label(h,"—",15,LIGHT)
	if not hint.is_empty():
		for item in [k,fields[key]]:
			item.mouse_filter=Control.MOUSE_FILTER_STOP
			item.tooltip_text=hint
	if bar:
		var b:=ProgressBar.new()
		b.show_percentage=false
		b.custom_minimum_size.y=6
		b.max_value=1
		b.step=.001
		b.tooltip_text=hint
		var s:=StyleBoxFlat.new()
		s.bg_color=Color("#314444")
		s.set_corner_radius_all(3)
		b.add_theme_stylebox_override("background",s)
		b.add_theme_stylebox_override("fill",s.duplicate())
		p.add_child(b)
		meters[key]=b

func setup(m) -> void:
	menu=m
	limits=menu._backend.creation_limits()
	resized.connect(func(): vertical=size.x<890)
	add_theme_constant_override("separation",28)
	var left:=VBoxContainer.new()
	expand(left)
	left.size_flags_stretch_ratio=.86
	left.add_theme_constant_override("separation",12)
	add_child(left)
	label(left,"PROJETO XY     /     NOVO MUNDO",12,MINT)
	label(left,"Criar universo",28,LIGHT)
	input(left,"Nome do universo",title,"Meu universo")
	var h:=row(left)
	input(h,"Seed decimal de 64 bits",seed,menu._backend.random_seed())
	var random:=Button.new()
	random.text="Aleatória"
	place(h,random)
	random.size_flags_horizontal=Control.SIZE_SHRINK_END
	random.size_flags_vertical=Control.SIZE_SHRINK_END
	random.tooltip_text="Sortear uma nova seed de 64 bits"
	random.pressed.connect(func(): seed.text=menu._backend.random_seed(); update_estimate())
	h=row(left)
	for i in SIZES.size():
		sizes.add_item("%s  ·  %d × %d"%[["Experimental","Pequeno","Médio","Grande","Gigante"][i],SIZES[i],SIZES[i]])
	sizes.add_item("Personalizado")
	sizes.select(4)
	place(h,sizes)
	square.text="Quadrado"
	square.button_pressed=true
	square.add_theme_font_size_override("font_size",14)
	square.tooltip_text="Manter largura e comprimento iguais"
	h.add_child(square)
	h=row(left)
	input(h,"Largura  /  células",width,str(limits.default_size.x))
	input(h,"Comprimento  /  células",length,str(limits.default_size.y))
	h=row(left)
	var group:=VBoxContainer.new()
	expand(group)
	h.add_child(group)
	label(group,"Profundidade geológica")
	for d in DEPTHS: depths.add_item("%d m"%d)
	depths.add_item("Personalizada")
	depths.select(2)
	place(group,depths)
	input(h,"Metros",depth,str(int(limits.default_depth)))
	label(left,"Escala fixa   %d m / célula      ·      Chunks   %d × %d"%[limits.scale,limits.chunk,limits.chunk],14)
	var toggle:=Button.new()
	toggle.text="＋   Configurações avançadas"
	toggle.alignment=HORIZONTAL_ALIGNMENT_LEFT
	toggle.flat=true
	toggle.add_theme_font_size_override("font_size",14)
	toggle.add_theme_color_override("font_color",MINT)
	left.add_child(toggle)
	left.add_child(details)
	details.hide()
	toggle.pressed.connect(func():
		details.visible=not details.visible
		toggle.text=("−" if details.visible else "＋")+"   Configurações avançadas")
	h=row(details)
	input(h,"Base  /  s por s real",base,str(limits.base))
	input(h,"Descrição opcional",description,"")
	warning.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	warning.add_theme_font_size_override("font_size",14)
	warning.add_theme_color_override("font_color",COLORS[2])
	left.add_child(warning)
	var space:=Control.new()
	space.size_flags_vertical=Control.SIZE_EXPAND_FILL
	left.add_child(space)
	h=row(left)
	cancel.text="Cancelar"
	place(h,cancel)
	cancel.pressed.connect(menu._home)
	create.text="Criar universo"
	place(h,create)
	create.custom_minimum_size.y=43
	cancel.custom_minimum_size.y=43
	create.size_flags_stretch_ratio=1.65
	create.add_theme_stylebox_override("normal",box(MINT,MINT))
	create.add_theme_stylebox_override("hover",box(MINT.lightened(.18),MINT))
	for key in ["font_color","font_hover_color"]: create.add_theme_color_override(key,Color("#102824"))
	create.pressed.connect(submit)
	var panel:=PanelContainer.new()
	expand(panel)
	panel.add_theme_stylebox_override("panel",box(Color("#122021"),Color("#344d4a"),20))
	add_child(panel)
	var right:=VBoxContainer.new()
	right.add_theme_constant_override("separation",9)
	panel.add_child(right)
	right.add_child(Control.new())
	h=row(right)
	expand(label(h,"Estimativas",22,LIGHT))
	fields.status=label(h,"",14,MINT)
	metric(right,"extent","Extensão real")
	metric(right,"area","Área  /  volume","Volume de referência sem descontar os poros.")
	metric(right,"cells","Células  /  chunks","Inclui chunks parciais nas bordas.")
	metric(right,"depth","Profundidade","Os primeiros 20 m alimentam o solo. O subsolo é consultado sob demanda.")
	right.add_child(HSeparator.new())
	metric(right,"ram","RAM na simulação","Base do motor e estruturas dinâmicas. Faixa aproximada, dependente da seed.")
	metric(right,"peak","Pico ao gerar / carregar","Margem superior sobre a RAM disponível, incluindo a troca de mundos.",true)
	metric(right,"save","Cada salvamento","Estado comprimido com Zstandard. Pode crescer com a simulação.")
	metric(right,"copies","Autosaves e backup","Reserva para as revisões automáticas configuradas e um backup.",true)
	metric(right,"time","Geração","Estimativa inicial em segundos, antes do salvamento.")
	metric(right,"rate","Ritmo temporal","Ticks por segundo em modo normal, se houver histórico comparável.")
	right.add_child(HSeparator.new())
	fields.machine=label(right,"",13)
	fields.machine.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	fields.machine.mouse_filter=Control.MOUSE_FILTER_STOP
	fields.extra=label(right,"",13)
	fields.extra.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	fields.note=label(right,"",13,MINT)
	fields.note.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	sizes.item_selected.connect(preset)
	depths.item_selected.connect(func(i: int):
		if i<DEPTHS.size(): depth.text=str(DEPTHS[i])
		else: depth.grab_focus(); depth.select_all()
		update_estimate())
	square.toggled.connect(func(on: bool):
		if on: length.text=width.text
		else: sizes.select(5)
		update_estimate())
	width.text_changed.connect(dim_changed.bind(length))
	length.text_changed.connect(dim_changed.bind(width))
	depth.text_changed.connect(func(_s: String): depths.select(8); update_estimate())
	for f in [title,seed,base,description]:
		f.text_changed.connect(func(_s: String): update_estimate())
	update_estimate()

func preset(i: int) -> void:
	square.set_pressed_no_signal(i<SIZES.size())
	if i<SIZES.size():
		width.text=str(SIZES[i])
		length.text=width.text
	else:
		width.grab_focus()
		width.select_all()
	update_estimate()

func dim_changed(s: String,other: LineEdit) -> void:
	sizes.select(5)
	if square.button_pressed: other.text=s
	update_estimate()

func _process(delta: float) -> void:
	if not is_visible_in_tree(): return
	if not menu._job.is_empty(): return
	elapsed+=delta
	if elapsed>2.0:
		update_estimate()

func invalid(msg: String) -> void:
	values={}
	for f: Label in fields.values(): f.text="—"
	for b: ProgressBar in meters.values(): b.value=0
	fields.status.text="Dados insuficientes"
	fields.status.add_theme_color_override("font_color",COLORS[4])
	create.disabled=true
	warning.text=msg

func grouped(n: int) -> String:
	var s:=str(n)
	var pos:=s.length()-3
	while pos>0:
		s=s.insert(pos,".")
		pos-=3
	return s

func band(n: float,unit: String) -> String:
	var fmt:="%.2f – %.2f " if n<10 else "%.0f – %.0f "
	return fmt%[n*(1-values.margin),n*(1+values.margin)]+unit

func update_estimate() -> void:
	elapsed=0
	cancel.disabled=not menu._job.is_empty()
	if title.text.strip_edges().is_empty() or title.text.to_utf8_buffer().size()>320 or description.text.to_utf8_buffer().size()>4096:
		invalid("Confira o nome e o tamanho da descrição.")
		return
	for f in [width,length,base]:
		if f.text.length()>4 or not f.text.is_valid_int() or int(f.text)<1 or int(f.text)>(3600 if f==base else int(limits.axis)):
			invalid("Use uma base de 1 a 3600 s." if f==base else "Informe de 1 a %d células em cada eixo."%limits.axis)
			return
	var d:=depth.text.replace(",",".")
	if not d.is_valid_float() or not (float(d)>=.01 and float(d)<=limits.depth):
		invalid("A profundidade deve ficar entre 0,01 e %d m."%limits.depth)
		return
	dimensions=Vector2i(int(width.text),int(length.text))
	values=menu._backend.estimate_world(seed.text,dimensions,float(d),int(base.text))
	if values.has("error"):
		invalid(values.error)
		return
	var level:=int(values.risk) if int(values.risk)>=0 else 4
	var color: Color=COLORS[level]
	fields.status.text="●  "+STATUS[level]
	fields.status.add_theme_color_override("font_color",color)
	fields.extent.text="%.2f × %.2f km"%[values.width,values.length]
	fields.area.text="%s km²   /   %s km³"%[str(snappedf(values.area,.0001)),String.num(values.volume,9)]
	fields.cells.text=grouped(int(values.cells))+"   /   "+grouped(int(values.chunks))
	fields.depth.text="%s m"%d
	fields.ram.text=band(values.ram,"MiB")
	fields.peak.text=band(values.peak,"MiB")
	fields.save.text=band(values.save,"MiB")
	fields.copies.text=band(values.copies,"MiB")
	fields.time.text=band(values.seconds,"s")
	fields.rate.text="≈ %.0f ticks/s"%values.tps if values.tps>0 else "Histórico insuficiente"
	for k: String in meters:
		meters[k].value=values.pressure if k=="peak" else values.disk_pressure
		meters[k].get_theme_stylebox("fill").bg_color=color
	var cpu:=String(values.cpu).strip_edges()
	var gpu:=String(values.adapter).strip_edges()
	var memory:="%.1f de %.1f GiB livres"%[values.available/1024.,values.total/1024.] if values.total>0 else "indisponível"
	var disk:="%.1f GiB livres"%(values.free/1024.) if values.disk_known else "indisponível"
	fields.machine.text="%s  ·  %d núcleos / %d threads\n%s  ·  %.0f MiB dedicados\nRAM  %s    ·    Disco  %s"%[cpu if cpu else "CPU indisponível",values.cores,values.threads,gpu if gpu else "GPU indisponível",values.vram,memory,disk]
	fields.machine.tooltip_text="RAM base ≈ %.0f MiB  ·  dinâmica ≈ %.0f MiB\nTexturas ≈ %.1f MiB  ·  compartilhada até %.0f MiB\nEspaço temporário ≈ %.1f MiB\n%.0f colunas de ar  ·  ≈ %.0f bacias"%[values.base,values.dynamic,values.gpu,values.shared,values.temporary,values.air,values.basins]
	fields.extra.text="Motor ≈ %.0f MiB   ·   Dinâmica ≈ %.0f MiB   ·   Texturas ≈ %.1f MiB\nTemporário ≈ %.1f MiB   ·   %s"%[values.base,values.dynamic,values.gpu,values.temporary,"GPU com memória compartilhada" if values.integrated else "Reserva de trabalho"]
	fields.note.text="Previsão local  ·  %d amostras próximas  ·  margem de ±%d%%"%[values.samples,roundi(values.margin*100)]
	warning.text=""
	if level in [2,3]: warning.text="Pouca folga disponível. Um mundo menor reduz o risco de lentidão ou falha."
	if not values.possible: warning.text="O disco de destino está cheio."
	create.disabled=not values.possible or not menu._job.is_empty()

func submit() -> void:
	update_estimate()
	if create.disabled: return
	menu._start_new(title.text,description.text,seed.text,dimensions,float(depth.text.replace(",",".")),int(base.text))
	update_estimate()
