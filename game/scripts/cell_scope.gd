extends Control

# A single pixel grid for the selected sphere. No organelles or model particles.
var sample: Dictionary={}

func _ready() -> void:
	mouse_filter=MOUSE_FILTER_IGNORE
	custom_minimum_size=Vector2(280,222)
	size_flags_vertical=SIZE_EXPAND_FILL

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO,size),Color("#091824"))
	var mid:=(size*.5).round()
	for x in range(0,int(size.x),16):
		draw_line(Vector2(x,0),Vector2(x,size.y),Color("#132b39"))
	for y in range(0,int(size.y),16):
		draw_line(Vector2(0,y),Vector2(size.x,y),Color("#132b39"))
	var font:=ThemeDB.fallback_font
	if not sample.has("state") or sample.state==2:
		var caption:="Conteúdo liberado no meio" if sample.has("state") else "Nenhuma célula selecionada"
		draw_string(font,Vector2(0,mid.y),caption,HORIZONTAL_ALIGNMENT_CENTER,size.x,15,Color("#bad1dd"))
		return
	var scale_px:=minf(size.x*.37,size.y*.365)/pow(float(sample.v0)*3/(4*PI),1.0/3.0)
	var r:=float(sample.r)*scale_px
	var radius:=ceili(r/4)
	var warn: bool=sample.state==1
	var outer:=Color("#ffbd76") if warn else Color("#8ef1d2")
	var inner:=Color("#d08e54") if warn else Color("#4faea6")
	var slack:=maxf(0,float(sample.rest)/float(sample.area)-1)
	for j in range(-radius,radius+1):
		for i in range(-radius,radius+1):
			var p:=Vector2(i,j)*4
			var q:=p.length()/maxf(.01,r)
			if q>1: continue
			var colour: Color
			if q>.945: colour=outer
			elif q>.902: colour=Color("#123444")
			elif q>.853: colour=inner
			else:
				var z:=sqrt(maxf(0,1-q*q))
				var light:=snappedf(clampf(.55*z-.27*(p.x+p.y)/r+.12,0,1),.16)
				colour=Color("#10304d").lerp(Color("#3b9cae"),light)
			draw_rect(Rect2(mid+p-Vector2(2,2),Vector2(4,4)),colour)
	draw_string(font,Vector2(9,17),"XY   /   %d"%sample.id,HORIZONTAL_ALIGNMENT_LEFT,-1,12,Color("#8fb1c5"))
	var units:=pow(10,floor(log(54/scale_px*1e6)/log(10.0)))
	if units*scale_px*1e-6<18: units*=5
	var len_px:=units*scale_px*1e-6
	var bar:=Vector2(12,size.y-11)
	draw_line(bar,bar+Vector2(len_px,0),Color.WHITE,2)
	draw_string(font,bar-Vector2(0,7),"%s µm"%String.num(units,2),HORIZONTAL_ALIGNMENT_LEFT,-1,12,Color.WHITE)
	draw_string(font,Vector2(0,size.y-10),"Folga %.1f%%   "%(slack*100),HORIZONTAL_ALIGNMENT_RIGHT,size.x,12,outer)
