extends Node2D

# All positions are in the terrain's coordinate system. Symbols are screen-sized.
var view
var enabled:=false
var timer:=0.0
var points: Array=[]
var scale_px:=1.0
var last_bounds:=Rect2()

func _process(dt: float) -> void:
	visible=enabled and not view.dock.turbo_on
	if not visible: return
	timer-=dt
	var zoom: float=view._camera.zoom.x
	var extent:=get_viewport_rect().size/zoom
	var bounds:=Rect2(view._camera.position-extent*.5,extent)
	if timer>0 and bounds==last_bounds: return
	last_bounds=bounds
	timer=.4
	scale_px=1/zoom
	points=view._world.cell_markers(bounds)
	queue_redraw()

func _draw() -> void:
	for p: Vector3 in points:
		var col: Color=[Color("#83ffdd"),Color("#ffd17c"),Color("#ff8377")][int(p.z)]
		var center:=Vector2(p.x,p.y)
		draw_circle(center,7*scale_px,Color("#071421"))
		draw_circle(center,5*scale_px,col,false,2*scale_px)
		if p.z<2: draw_rect(Rect2(center-Vector2.ONE*scale_px,Vector2.ONE*2*scale_px),col)
