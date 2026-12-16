extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var errors:=0
func _initialize() -> void:
	call_deferred("run")

func check(ok: bool,note: String) -> void:
	if not ok:
		errors+=1
		push_error(note)

func run() -> void:
	var v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	var w: XYWorld=v._world
	check(w.create_configured_world("425729344589",Vector2i(256,256),32,10,20).is_empty(),"criação")
	v._publish_world()
	var d=v.dock
	var c:=w.lab_clock()
	check(c.base==60 and c.epoch==43200 and c.state=="paused","escala")
	check(w.time_base(2) and not w.time_base(0),"ajuste")
	d.open("world")
	d.sync()
	check(d.time_label.text.contains("01/01/0001") and d.time_label.text.contains("12:00:00"),"calendário")
	d.toggle_turbo()
	check(w.lab_clock().turbo and d.current=="turbo" and not v._terrain.visible,"turbo")
	d.objective.text="31/02/0001 18:00:00"
	d.set_deadline()
	check(not d.warning.text.is_empty() and w.lab_clock().state=="paused","data inválida")
	d.objective.text="01/01/0001 12:10:03"
	d.set_deadline()
	var timeout:=Time.get_ticks_msec()+20000
	while w.lab_clock().state=="running" and Time.get_ticks_msec()<timeout:
		await process_frame
	d.sync()
	c=w.lab_clock()
	check(c.tick==603*60 and c.state=="paused" and c.pending==0 and c.target==0,"parada exata")
	check(c.sleeping+c.stable+c.active+c.critical>0 and c.mib>0,"painel")
	d.toggle()
	await create_timer(.1).timeout
	d.toggle()
	check(w.lab_clock().tick>c.tick and w.lab_clock().state=="paused","interrupção")
	d.speed(4)
	check(not d.turbo_on and v._terrain.visible and w.lab_clock().rate==4,"retorno ao mapa")
	if not errors: print("XY_SMOKE PASS")
	quit(1 if errors else 0)
