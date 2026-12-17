extends Control

const COLORS:=[Color("#75edc2"),Color("#ffce7b"),Color("#ea8f98"),Color("#8fc7ff"),Color("#c5a8ff")]
const LABELS:=["ATP","ADP","AMP","NAD⁺","NADH"]
var points: Array=[]

func _ready() -> void:
	custom_minimum_size=Vector2(260,125)
	mouse_filter=MOUSE_FILTER_IGNORE

func _draw() -> void:
	var font:=ThemeDB.fallback_font
	var edge:=Color("#284051")
	var ink:=Color("#aec7d6")
	var x:=42.0
	var w:=size.x-x-8
	var h:=size.y-47
	draw_rect(Rect2(Vector2.ZERO,size),Color("#081521"))
	for j in 5:
		draw_string(font,Vector2(9+j*(size.x-12)/5,15),LABELS[j],HORIZONTAL_ALIGNMENT_LEFT,-1,12,COLORS[j])
	if points.size()<2:
		draw_string(font,Vector2(0,73),"Avance para registrar o histórico",HORIZONTAL_ALIGNMENT_CENTER,size.x,14,ink)
		return
	var high:=.01
	for p in points:
		for i in range(1,6): high=maxf(high,p[i])
	high=ceilf(high*10)/10
	var start: float=points.front()[0]
	var end: float=points.back()[0]
	for i in 3:
		var y:=24+h*i*.5
		draw_line(Vector2(x,y),Vector2(x+w,y),edge)
		draw_string(font,Vector2(5,y+4),"%.2f"%(high*(1-.5*i)),HORIZONTAL_ALIGNMENT_LEFT,-1,11,ink)
	draw_string(font,Vector2(5,size.y-5),"mM",HORIZONTAL_ALIGNMENT_LEFT,-1,11,ink)
	draw_string(font,Vector2(x,size.y-5),"%.2f s"%start,HORIZONTAL_ALIGNMENT_LEFT,-1,11,ink)
	draw_string(font,Vector2(x,size.y-5),"%.2f s"%end,HORIZONTAL_ALIGNMENT_RIGHT,w,11,ink)
	for j in 5:
		var line:=PackedVector2Array()
		for p in points:
			line.append(Vector2(x+w*(p[0]-start)/maxf(.0000001,end-start),24+h*(1-p[j+1]/high)))
		draw_polyline(line,COLORS[j],1.7,true)
