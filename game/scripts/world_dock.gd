extends PanelContainer

# Each entry links a navigation icon to a panel, command or map family.
const RATES := [1,2,4,10,50,100]
const TABS := [
	["world","Universo","M3 12a9 9 0 1 1 18 0a9 9 0 1 1-18 0M3 12h18M12 3Q4 12 12 21Q20 12 12 3"],
	["maps","Mapas e visualização","M2 7l10-5 10 5-10 5zM2 12l10 5 10-5M2 17l10 5 10-5"],
	["cell","Inspeção da célula","M3 9V4h6m6 0h6v5m0 6v5h-6m-6 0H3v-5M8 12a4 4 0 1 1 8 0a4 4 0 1 1-8 0"],
	["stats","Geografia, matéria e térmica","M3 20V4m0 16h18M7 15v-5m5 5V4m5 11V8"],
	["lab","Laboratórios de física, química e ambiente","M9 3h6m-5 0v7L4 20q0 1 2 1h12q2 0 2-1L14 10V3M8 14h8"],
	["bio","Laboratório bioquímico","M9 6a3 3 0 1 1-6 0a3 3 0 1 1 6 0M21 10a3 3 0 1 1-6 0a3 3 0 1 1 6 0M12 19a3 3 0 1 1-6 0a3 3 0 1 1 6 0M9 7l6 2M7 9l2 7M16 13l-5 4"],
	["cells","Laboratório celular","M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0M6 12a6 6 0 1 0 12 0a6 6 0 1 0-12 0"],
	["air","Atmosfera","M3 8h10a3 3 0 1 0-3-3M2 12h17a2 2 0 1 0-2-2M4 16h10a3 3 0 1 1-3 3"],
	["water","Hidrologia","M12 2Q5 11 5 15a7 7 0 1 0 14 0Q19 11 12 2M9 15q0 3 3 3"],
	["climate","Clima e meteorologia","M10 9a5 5 0 1 0-5 7h13a4 4 0 1 0-2-7A6 6 0 0 0 6 7M6 19h8m3 0h1"],
	["soil","Solo e nutrientes","M3 7h18M3 12q4-3 9 0t9 0M3 17q4-3 9 0t9 0M6 4h4m4 0h3M8 20h4"],
	["biome","Biomas e vegetação","M5 18Q0 6 21 3Q21 23 5 18M3 21L15 10M10 15v-4"],
	["habitat","Habitabilidade","M12 21L3 12Q-1 4 7 3Q10 3 12 6Q14 3 17 3Q25 4 21 12zM5 11h4l2-3 2 6 2-3h4"],
	["perf","Desempenho","M2 13h5l3-9 4 16 3-9 2 2h3"],
	["settings","Configurações","M3 7h4m4 0h10M3 17h10m4 0h4M7 7a2 2 0 1 0 4 0a2 2 0 1 0-4 0M13 17a2 2 0 1 0 4 0a2 2 0 1 0-4 0"],
	["menu","Pausa e salvamento   ·   Esc","M4 6h16M4 12h16M4 18h16"]
]
const FAMILIES := {"habitat":[56,57,-1],"air":[24,30,6],"water":[31,39,7],"climate":[40,46,5],"soil":[47,54,8],"biome":[55,55,-1]}
const MINT := Color("#79e9c1")
var view
var panel: PanelContainer
var current := ""
var nav := {}
var speeds := {}
var turbo_button:=Button.new()
var turbo_box:=VBoxContainer.new()
var turbo_info:=Label.new()
var objective:=LineEdit.new()
var warning:=Label.new()
var turbo_on:=false
var play := Button.new()
var time_label := Label.new()
var actual := Label.new()
var header := Label.new()
var choices := GridContainer.new()
var controls := HBoxContainer.new()
var tools := HBoxContainer.new()
var content: VBoxContainer
var section := HBoxContainer.new()
var _pulse: Tween
var _play_icon: Texture2D
var _pause_icon: Texture2D
var _elapsed := 0.0

func box(color: Color, border: Color, radius:=9) -> StyleBoxFlat:
	var s:=StyleBoxFlat.new()
	s.bg_color=color
	s.border_color=border
	s.set_border_width_all(1)
	s.set_corner_radius_all(radius)
	s.content_margin_left=5
	s.content_margin_right=5
	s.content_margin_top=4
	s.content_margin_bottom=4
	return s

func glyph(path: String) -> Texture2D:
	var img:=Image.new()
	img.load_svg_from_string('<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22" viewBox="0 0 24 24"><path d="'+path+'" stroke="white" fill="none" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>',1.0)
	return ImageTexture.create_from_image(img)

func style(b: Button) -> void:
	b.focus_mode=Control.FOCUS_NONE
	b.add_theme_font_size_override("font_size",14)
	b.add_theme_stylebox_override("normal",box(Color.TRANSPARENT,Color.TRANSPARENT,6))
	b.add_theme_stylebox_override("hover",box(Color("#284146"),Color("#456463"),6))
	for state in ["pressed","hover_pressed"]:
		b.add_theme_stylebox_override(state,box(Color("#174940"),Color("#428f79"),6))
	for state in ["icon_normal_color","font_color"]:
		b.add_theme_color_override(state,Color("#cedeeb"))
	for state in ["icon_pressed_color","font_pressed_color","icon_hover_color"]:
		b.add_theme_color_override(state,MINT)

func setup(owner_view) -> void:
	view=owner_view
	name="Navigation"
	panel=view.get_node("HUD/Panel")
	content=panel.get_node("Margin/Content")
	var shell:=box(Color("#0d1923ef"),Color("#41565e"),12)
	shell.shadow_color=Color("#02070d55")
	shell.shadow_size=5
	add_theme_stylebox_override("panel",shell)
	var stack:=VBoxContainer.new()
	add_child(stack)
	stack.add_theme_constant_override("separation",3)
	stack.add_child(tools)
	tools.add_theme_constant_override("separation",2)
	for entry: Array in TABS:
		var b:=Button.new()
		b.icon=glyph(entry[2])
		b.tooltip_text=entry[1]
		b.icon_alignment=HORIZONTAL_ALIGNMENT_CENTER
		b.toggle_mode=true
		style(b)
		b.size_flags_horizontal=SIZE_EXPAND_FILL
		b.pressed.connect(open.bind(entry[0]))
		tools.add_child(b)
		nav[entry[0]]=b
	var line:=ColorRect.new()
	line.color=Color("#364951")
	line.custom_minimum_size.y=1
	stack.add_child(line)
	stack.add_child(controls)
	controls.add_theme_constant_override("separation",1)
	_play_icon=glyph("M6 4l14 8-14 8z")
	_pause_icon=glyph("M7 5h3v14H7zM15 5h3v14h-3z")
	style(play)
	play.add_theme_color_override("icon_normal_color",MINT)
	play.icon_alignment=HORIZONTAL_ALIGNMENT_CENTER
	play.custom_minimum_size.x=39
	play.pressed.connect(toggle)
	controls.add_child(play)
	for rate: int in RATES:
		var b:=Button.new()
		b.text=str(rate)+"×"
		b.toggle_mode=true
		style(b)
		b.tooltip_text="Multiplicar a escala base por %d" % rate
		b.custom_minimum_size.x=36 if rate<10 else 44 if rate<100 else 53
		b.pressed.connect(speed.bind(rate))
		controls.add_child(b)
		speeds[rate]=b
	style(turbo_button)
	turbo_button.text="Turbo"
	turbo_button.toggle_mode=true
	turbo_button.tooltip_text="Máximo sustentável · suspender o mapa"
	turbo_button.pressed.connect(toggle_turbo)
	controls.add_child(turbo_button)
	controls.add_child(VSeparator.new())
	var labels:=VBoxContainer.new()
	labels.size_flags_horizontal=SIZE_EXPAND_FILL
	labels.add_theme_constant_override("separation",-2)
	controls.add_child(labels)
	for l in [time_label,actual]:
		l.horizontal_alignment=HORIZONTAL_ALIGNMENT_CENTER
		l.add_theme_font_size_override("font_size",13 if l==time_label else 12)
		l.add_theme_color_override("font_color",Color("#ecf4fb") if l==time_label else MINT)
		labels.add_child(l)
	# Keep the original scene controls and bindings, with one active drawer.
	for p in [panel,view._lab,view._stats_panel]:
		p.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
		p.size=Vector2(458,500)
		p.add_theme_stylebox_override("panel",box(Color("#101e28f5"),Color("#445f67"),11))
		p.hide()
	var scroll:=ScrollContainer.new()
	var margin:=panel.get_node("Margin")
	panel.add_child(scroll)
	margin.reparent(scroll,false)
	margin.size_flags_horizontal=SIZE_EXPAND_FILL
	content.add_child(section)
	content.move_child(section,0)
	header.add_theme_font_size_override("font_size",19)
	header.add_theme_color_override("font_color",MINT)
	header.size_flags_horizontal=SIZE_EXPAND_FILL
	section.add_child(header)
	var close:=Button.new()
	style(close)
	close.icon=glyph("M6 6l12 12M6 18L18 6")
	close.tooltip_text="Recolher painel"
	close.pressed.connect(open.bind(""))
	section.add_child(close)
	choices.columns=2
	content.add_child(choices)
	content.move_child(choices,1)
	content.add_child(turbo_box)
	turbo_box.hide()
	turbo_box.add_theme_constant_override("separation",10)
	turbo_info.add_theme_color_override("font_color",Color("#c2ede1"))
	turbo_box.add_child(turbo_info)
	var hint:=Label.new()
	hint.text="Parar em uma data do universo  ·  dia/mês/ano"
	turbo_box.add_child(hint)
	objective.placeholder_text="DD/MM/AAAA HH:MM:SS"
	objective.max_length=24
	turbo_box.add_child(objective)
	var row:=HBoxContainer.new()
	for op in [["Até a data",set_deadline],["Sem alvo",clear_deadline],["Voltar ao mapa",toggle_turbo]]:
		var action:=Button.new()
		action.text=op[0]
		action.size_flags_horizontal=SIZE_EXPAND_FILL
		action.pressed.connect(op[1])
		row.add_child(action)
	turbo_box.add_child(row)
	warning.autowrap_mode=TextServer.AUTOWRAP_WORD_SMART
	warning.add_theme_color_override("font_color",Color("#ffc390"))
	turbo_box.add_child(warning)
	for target in [view._lab,view._stats_panel,content]:
		target.minimum_size_changed.connect(arrange.call_deferred)
	get_viewport().size_changed.connect(arrange)
	arrange()
	sync()

func arrange() -> void:
	var screen:=get_viewport_rect().size
	var f:=minf(1.0,(screen.x-30)/690.0)
	f=clampf(minf(f,screen.y/440.0),0.32,1.0)
	var edge:=roundf(14*f)
	scale=Vector2.ONE*f
	size=Vector2(690,0)
	reset_size()
	size.x=maxf(size.x,690)
	position=Vector2(edge,screen.y-edge-ceilf(size.y*f))
	var top:=position.y-edge
	for p in [panel,view._lab,view._stats_panel]:
		var height:=minf(620,top/f-12)
		if p==panel:
			height=minf(height,maxf(118,content.get_combined_minimum_size().y+42))
		p.scale=scale
		p.size=Vector2(458,height)
		p.position=Vector2(edge,top-p.size.y*f)

func toggle() -> void:
	if not view.navigation_enabled or view._info.is_empty(): return
	var w: XYWorld=view._world
	w.lab_control("pause" if w.lab_clock().state=="running" else "start")
	sync()

func speed(rate: int) -> void:
	if view.navigation_enabled and not view._info.is_empty():
		if turbo_on: toggle_turbo()
		view._world.lab_speed(rate)
	sync()

func tick(delta: float) -> void:
	_elapsed+=delta
	if _elapsed>=(0.5 if turbo_on else 0.2):
		_elapsed=0
		sync()

func duration(seconds: float) -> String:
	var n:=ceili(seconds)
	return "%dh %02dm" % [n/3600,n/60%60] if n>=3600 else "%dm %02ds" % [n/60,n%60]

# Civil dates change at midnight. The astronomical year remains fractional.
func date_text(day: int,year_days: float) -> String:
	var year:=floori(day/year_days)
	var ordinal:=day-ceili(year*year_days)
	var count:=ceili((year+1)*year_days)-ceili(year*year_days)
	var month:=0
	if count in [365,366]:
		for length in [31,28+count-365,31,30,31,30,31,31,30,31,30,31]:
			if ordinal<length: break
			ordinal-=length
			month+=1
	else:
		month=ordinal*12/count
		ordinal-=ceili(month*count/12.)
	return "%02d/%02d/%04d" % [ordinal+1,month+1,year+1]

func sync() -> void:
	var c: Dictionary=view._world.lab_clock() if not view._info.is_empty() else {}
	var playing: bool=c.get("state","")=="running"
	play.icon=_pause_icon if playing else _play_icon
	play.tooltip_text=("Pausar" if playing else "Retomar")+"   ·   Espaço"
	var rate: int=c.get("rate",1)
	turbo_on=c.get("turbo",false)
	turbo_button.set_pressed_no_signal(turbo_on)
	for r in speeds:
		speeds[r].set_pressed_no_signal(rate==r and not turbo_on)
	var t:=floori(c.get("simulated_s",0)+c.get("epoch",0))
	var base:=int(c.get("base",60))
	var speed_now:=float(c.get("effective",0.0)) if playing else 0.0
	time_label.text="%s   ·   %02d:%02d:%02d   ·   %s" % [date_text(t/86400,c.get("year_days",365.2422)),t/3600%24,t/60%60,t%60,"Ativo" if playing else "Pausa"]
	actual.text="%d×   ·   Real %.1f×   ·   Dia %s" % [base*rate,speed_now,duration(86400./speed_now) if speed_now>0 else "—"]
	for r in speeds:
		speeds[r].tooltip_text="%d s simulados por segundo real" % (base*r)
	if turbo_on:
		actual.text="Turbo   ·   Real %.1f×   ·   Dia %s" % [speed_now,duration(86400./speed_now) if speed_now>0 else "—"]
		if current!="turbo": open("turbo")
		var eta: String="Sem alvo"
		if c.target>0:
			var until:=floori(c.target/float(c.hz)+c.epoch)
			eta="Alvo  %s  %02d:%02d:%02d   ·   %s" % [date_text(until/86400,c.year_days),until/3600%24,until/60%60,until%60,duration((c.target-c.tick)/float(c.hz)/speed_now) if speed_now>0 else "—"]
		var cpu: String="%.0f%%" % c.cpu if c.cpu>=0 else "…"
		turbo_info.text=("Tempo simulado   %s    ·    %.1f× real\nCPU   %s    ·    RAM   %.0f MiB\n\nBacias adormecidas   %d    ·    Estáveis   %d\nAtivas   %d    ·    Críticas   %d\n\n%s" % [duration(c.simulated_s),speed_now,cpu,c.mib,c.sleeping,c.stable,c.active,c.critical,eta])
	if current=="perf" and not c.is_empty():
		view._diagnostics.text=view._diagnostics.text.split("\nFila ")[0]+"\nFila %d ticks   ·   Admissão limitada %.2f s\n%.4f ms/tick   ·   Tick %d" % [c.pending,c.throttled_s,c.tick_ms,c.tick]
	if not c.get("error","").is_empty(): actual.text=c.error

func toggle_turbo() -> void:
	if not view.navigation_enabled or view._info.is_empty(): return
	if not view._world.turbo(not turbo_on,0): return
	sync()
	warning.text=""
	if not turbo_on and current=="turbo":
		open("")
	view._terrain.visible=not turbo_on

func clear_deadline() -> void:
	view._world.turbo(true,0)
	warning.text=""
	sync()

func set_deadline() -> void:
	var c: Dictionary=view._world.lab_clock()
	var fields:=objective.text.strip_edges().replace("/", " ").replace(":", " ").split(" ",false)
	warning.text="Informe uma data futura em DD/MM/AAAA HH:MM:SS."
	if fields.size()!=6: return
	for value in fields:
		if not value.is_valid_int() or int(value)<0: return
	var year:=int(fields[2])
	if year<1 or year>100000 or int(fields[3])>=24 or int(fields[4])>=60 or int(fields[5])>=60: return
	var day:=ceili((year-1)*c.year_days)
	var last:=ceili(year*c.year_days)
	var desired:="%02d/%02d/%04d" % [int(fields[0]),int(fields[1]),year]
	while day<last and date_text(day,c.year_days)!=desired: day+=1
	if day==last: return
	var seconds:=day*86400+int(fields[3])*3600+int(fields[4])*60+int(fields[5])
	if view._world.turbo(true,ceili((seconds-c.epoch)*c.hz)):
		warning.text=""
		objective.release_focus()
		if c.state!="running": toggle()
		sync()

func mark(key: String) -> void:
	current=key
	for k in nav: nav[k].set_pressed_no_signal(k==key)

func shortcut(title: String, action: Callable) -> void:
	var b:=Button.new()
	b.text=title
	b.size_flags_horizontal=SIZE_EXPAND_FILL
	b.pressed.connect(action)
	choices.add_child(b)

func show_lab(index: int) -> void:
	panel.hide()
	view._show_lab(true)
	view._lab._tabs.current_tab=index
	arrange()

func geology() -> void:
	view._change_mode(5)
	view._show_detail(true,2)

func open(key: String) -> void:
	if key in ["menu","settings"]:
		nav[key].set_pressed_no_signal(false)
		view.menu_requested.emit(key=="settings")
		return
	if turbo_on and key!="turbo":
		view._world.turbo(false,0)
		sync()
		view._terrain.show()
	if key==current: key=""
	view.cells.hide()
	view.bio.hide()
	view._show_lab(false)
	view._show_detail(false,view._detail_page)
	panel.hide()
	mark(key)
	if key.is_empty(): return
	if key=="cells":
		view.cells.open()
		return
	if key=="bio":
		view.bio.open()
		return
	if key=="lab":
		show_lab(view._lab._tabs.current_tab)
		return
	if key=="stats":
		view._show_detail(true,0)
		arrange()
		return
	for item in choices.get_children():
		choices.remove_child(item)
		item.queue_free()
	for e: Array in TABS:
		if e[0]==key: header.text=e[1]
	if key=="turbo": header.text="Turbo   ·   Mapa suspenso"
	var family:=FAMILIES.has(key)
	var inspect:=family or key=="cell"
	var world:=key=="world"
	for child in content.get_children():
		child.visible=child==section or child==choices
	turbo_box.visible=key=="turbo"
	for n in ["Summary","Solar","Help"]:
		content.get_node(n).visible=world
	if world:
		view._update_sun()
		view._seed_input.get_parent().visible=not view.managed_mode
		view._error.visible=not view._error.text.is_empty()
		view._status.visible=view._pending_generation
		view._progress.visible=view._pending_generation
	for n in ["SolarActions","MapMode","Legend"]:
		content.get_node(n).visible=key in ["world","maps","biome"] if n=="SolarActions" else key=="maps" or family
	view._diagnostics.visible=key=="perf"
	view._inspector.visible=inspect
	view.get_node("%CellScroll").custom_minimum_size.y=164 if inspect else 0
	if key=="maps":
		for i in [0,5,24,31,40,47,55,56]:
			shortcut(view.MODES[i],view._change_mode.bind(i))
	if key=="soil":
		shortcut("Intemperismo",view._change_mode.bind(61))
		shortcut("Alcalinidade",view._change_mode.bind(62))
		shortcut("Elementos",view._change_mode.bind(63))
	if key=="water":
		shortcut("Subsolo",view._change_mode.bind(58))
		shortcut("Infiltração",view._change_mode.bind(60))
	if key=="habitat":
		shortcut("Físico",view._change_mode.bind(56))
		shortcut("Solo e nutrientes",view._change_mode.bind(57))
		view.get_node("%CellScroll").custom_minimum_size.y=232
	if family:
		var group: Array=FAMILIES[key]
		if view._selector.selected<group[0] or view._selector.selected>group[1]:
			view._change_mode(group[0])
		if group[2]>=0: shortcut("Abrir laboratório",show_lab.bind(group[2]))
		shortcut("Mapa natural",view._change_mode.bind(0))
	if world:
		var label:=Label.new()
		label.text="Escala base (s por segundo real)"
		choices.add_child(label)
		var factor:=SpinBox.new()
		factor.min_value=1
		factor.max_value=3600
		factor.value=view._world.lab_clock().base
		factor.value_changed.connect(func(x: float): view._world.time_base(int(x)); sync())
		choices.add_child(factor)
	if world or key=="maps": shortcut("Visão geral",view.reset_camera)
	if key=="cell" or key=="maps": shortcut("Geologia   ·   Perfil vertical",geology)
	if key in ["soil","water"]: view.get_node("%CellScroll").custom_minimum_size.y=223
	if key=="perf": view._update_diagnostics()
	if inspect: view._update_thermal_cell()
	panel.show()
	(panel.get_child(0) as ScrollContainer).scroll_vertical=0
	arrange()
	arrange.call_deferred()
	if _pulse: _pulse.kill()
	panel.modulate.a=0.35
	_pulse=create_tween()
	_pulse.tween_property(panel,"modulate:a",1.0,0.13)
