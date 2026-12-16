extends Control
# Same lithology palette as geography.gdshader. One clipped canvas per inspector.
const COLORS:=[Color(.55,.51,.48),Color(.73,.60,.61),Color(.35,.39,.44),Color(.84,.79,.66),
	Color(.76,.51,.35),Color(.69,.41,.36),Color(.66,.60,.52),Color(.91,.77,.54),Color(.57,.44,.35),Color(.65,.53,.41)]
const MINT:=Color("#7aebc0")
const INK:=Color("#e6f0ed")
const SUB:=Color("#a4bebb")
const TOP:=68.0
const HEIGHT:=201.0
var _column:={}
var _world: XYWorld
var selected:=0.0
var start:=0.0
var zoom:=1.0
var reading:={}
var total:=0.0

func _ready() -> void:
	custom_minimum_size.y=421
	mouse_filter=Control.MOUSE_FILTER_STOP
	tooltip_text="Clique para sondar a coluna. Role para navegar, use Ctrl + roda para ampliar e dê dois cliques para restaurar."

func set_column(column: Dictionary,world: XYWorld=null) -> void:
	var changed:bool=_column.get("cell")!=column.get("cell") or _world!=world
	_world=world
	_column=column
	visible=not column.is_empty()
	if visible:
		total=column.accounted_depth_m
		if changed:
			zoom=1
			start=0
			selected=total*.35
		probe(selected)
	queue_redraw()

func probe(d: float) -> void:
	selected=clampf(d,0,total)
	reading=_world.geological_probe(_column.cell,selected)
	queue_redraw()

func explore(scale_factor: float,fraction: float,scroll: float) -> void:
	var focus:=start+fraction*total/zoom
	zoom=clampf(zoom*scale_factor,1,4096)
	var span:=total/zoom
	start=clampf(focus+(scroll-fraction)*span,0,total-span)
	probe(clampf(selected,start,start+span))

func _gui_input(event: InputEvent) -> void:
	if _column.is_empty(): return
	if event is InputEventMouseButton and event.pressed:
		var f:=clampf((event.position.y-TOP)/HEIGHT,0,1)
		match event.button_index:
			MOUSE_BUTTON_WHEEL_UP,MOUSE_BUTTON_WHEEL_DOWN:
				var direction:=1.0 if event.button_index==MOUSE_BUTTON_WHEEL_UP else -1.0
				if event.ctrl_pressed: explore(pow(1.6,direction),f,0)
				elif zoom>1: explore(1,f,-.16*direction)
				else: probe(selected-direction*.04*total)
			MOUSE_BUTTON_LEFT:
				if event.double_click: explore(1./zoom,.5,0)
				elif event.position.y<TOP and event.position.x>size.x-78:
					explore(.5 if event.position.x<size.x-40 else 2.,(selected-start)*zoom/total,0)
				elif event.position.y>=TOP and event.position.y<=TOP+HEIGHT: probe(start+f*total/zoom)
			_: return
		accept_event()
	elif event is InputEventMouseMotion and event.button_mask&MOUSE_BUTTON_MASK_LEFT:
		probe(start+clampf((event.position.y-TOP)/HEIGHT,0,1)*total/zoom)
		accept_event()

func text(at: Vector2,s: String,pt:=13,tint:=INK) -> void:
	draw_string(get_theme_default_font(),at,s,HORIZONTAL_ALIGNMENT_LEFT,size.x-at.x-5,pt,tint)

func _draw() -> void:
	if _column.is_empty(): return
	draw_rect(Rect2(Vector2.ZERO,size),Color("#112021"))
	text(Vector2(12,23),"GEOLOGIA    /    PERFIL VERTICAL",13,MINT)
	text(Vector2(12,48),"Superfície  %.1f m     ·     Coluna  %.2f m"%[_column.surface_m,total],13)
	for j in 2:
		var x:=size.x-76+37*j
		draw_rect(Rect2(x,14,31,31),Color("#304948"))
		text(Vector2(x+9,36),"−" if j==0 else "+",19,MINT)
	var span:=total/zoom
	var cursor: Dictionary=_column.layers.back()
	var top:=0.0
	var last:=-100.0
	for layer: Dictionary in _column.layers:
		var bottom:=top+float(layer.thickness_m)
		if layer.thickness_m>0 and selected>=top: cursor=layer
		var a:=clampf((top-start)/span,0,1)*HEIGHT+TOP
		var b:=clampf((bottom-start)/span,0,1)*HEIGHT+TOP
		if b>a:
			draw_rect(Rect2(83,a,83,maxf(.75,b-a)),COLORS[layer.id])
			draw_line(Vector2(83,a),Vector2(166,a),Color("#172626"),.8)
			if b-a>15 and (a+b)*.5-last>16:
				last=(a+b)*.5
				text(Vector2(180,last+4),"%s   ·   %.2f m"%[layer.material,layer.thickness_m])
		top=bottom
	for j in 5:
		var y:=TOP+j*HEIGHT/4.
		text(Vector2(8,y+4),"%.2f"%(start+span*j/4.),12,SUB)
		draw_line(Vector2(69,y),Vector2(81,y),SUB)
	var marker:=TOP+(selected-start)/span*HEIGHT
	draw_line(Vector2(74,marker),Vector2(174,marker),MINT,2)
	draw_circle(Vector2(173,marker),3,MINT)
	text(Vector2(12,295),"%.2f m   /   %s   ·   %.2f m de espessura"%[selected,cursor.material,cursor.thickness_m],15,MINT)
	text(Vector2(12,319),"%.0f kg/m³    ·    Porosidade %.1f%%    ·    %.1f m³ de poros"%[cursor.dry_bulk_density,100*cursor.porosity,cursor.capacity])
	text(Vector2(12,342),"Temperatura ≈ %.2f °C    ·    Pressão ≈ %.3f MPa"%[reading.temperature,reading.pressure/1e6])
	text(Vector2(12,365),"Predominante   "+cursor.get("dominant","—"),13)
	text(Vector2(12,389),"Zoom %.1f×   ·   Ctrl + roda amplia   ·   Roda percorre"%zoom,12,SUB)
	text(Vector2(12,408),"Clique para sondar   ·   Duplo clique restaura a escala",12,SUB)
