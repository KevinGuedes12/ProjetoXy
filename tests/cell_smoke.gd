extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var out:=""
var failures:=0
func _initialize() -> void:
	call_deferred("run")

func check(ok: bool,what: String) -> void:
	if not ok:
		push_error(what)
		failures+=1

func shot(title: String) -> void:
	if out.is_empty(): return
	await create_timer(.25).timeout
	await RenderingServer.frame_post_draw
	check(root.get_texture().get_image().save_png(out.path_join(title+".png"))==OK,"captura")

func saved_experiment() -> void:
	var menu=preload("res://scenes/universes.tscn").instantiate()
	menu.storage_directory=ProjectSettings.globalize_path("res://../build/cell-tests/")+str(Time.get_unix_time_from_system()).replace(".","-")
	root.add_child(menu)
	current_scene=menu
	var backend: XYWorld=menu._backend
	check(backend.create_configured_world("425729344589",Vector2i(64,64),32,10).is_empty(),"ensaio separado")
	check(menu._begin("initial",0,0,"Teste controlado",""),"novo universo")
	while not menu._job.is_empty(): await process_frame
	var identifier: int=menu._active
	check(identifier>0,"universo publicado")
	menu._view.dock.open("cells")
	var lab=menu._view.cells
	lab.demo(0)
	lab.single()
	var saved:=backend.cell_report(1,1,true)
	check(saved.used>0,"produção antes de salvar")
	check(menu._start_save("manual"),"salvar pelo menu")
	while not menu._job.is_empty(): await process_frame
	var revision: int=backend.storage_revisions(identifier).rows[0].id
	lab.single()
	check(backend.cell_report(1,1,true).used>saved.used,"avançar após salvar")
	menu._load(identifier,revision)
	while not menu._job.is_empty(): await process_frame
	menu._view.dock.open("cells")
	check(menu._view.cells.id==1 and backend.cell_report(1,1,true)==saved,"restauração pelo menu")

func run() -> void:
	if not OS.get_cmdline_user_args().is_empty(): out=OS.get_cmdline_user_args()[0]
	var v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	var w: XYWorld=v._world
	check(w.create_configured_world("425729344589",Vector2i(256,256),32,10,100).is_empty(),"mundo")
	v._publish_world()
	await process_frame
	v.dock.open("cells")
	var panel=v.cells
	check(panel.visible and panel.last.count==0,"abertura")
	panel.demo(0)
	panel.single()
	check(panel.last.used>0 and panel.last.voltage!=0,"ATP e gradiente")
	await shot("01-potencial")
	panel.tabs.current_tab=2
	await process_frame
	check(panel.last.valid,"balanço")
	await shot("02-balanco")
	panel.tabs.current_tab=1
	panel.solute.select(panel.solute.get_item_index(135))
	panel.dose.value=50
	panel.add_material()
	panel.grow()
	check(panel.last.grown>0,"incorporação")
	v._clicked_cell=Vector2i(100,99)
	panel.move_cell()
	check(panel.last.x==1005 and panel.last.y==995,"reposicionamento em metros")
	panel.demo(2)
	panel.single()
	check(panel.last.occupants==2,"competição")
	await shot("03-competicao")
	panel.demo(1)
	for i in 6: panel.single()
	check(panel.last.state==1 and panel.last.tension>0,"tensão por inchaço")
	check(panel.chemistry.text.contains("indefinido"),"Nernst requer íons em ambos os lados")
	await shot("04-tensao")
	for i in 6: panel.single()
	check(panel.last.state==2 and panel.last.inner.is_empty(),"ruptura")
	await shot("05-ruptura")
	for dims in [Vector2i(1152,768),Vector2i(800,600),Vector2i(540,480)]:
		root.size=dims
		await process_frame
		await process_frame
		panel.arrange()
		var rect: Rect2=panel.get_global_rect()
		check(rect.position.x>=0 and rect.position.y>=0 and rect.end.x<=dims.x and rect.end.y<=v.dock.position.y,"dimensões %s %s"%[dims,rect])
	root.size=Vector2i(1152,768)
	panel.speed.select(2)
	panel.play()
	await process_frame
	panel.pause()
	w.lab_control("pause")
	check(not panel.last.running and w.lab_clock().rate==4,"controle do tempo")
	v.dock.open("cells")
	check(not panel.visible,"fechar")
	check(w.cell_markers(Rect2(0,0,256,256)).size()==4,"posições")
	var before:=w.cell_report(1,1,true)
	v.zoom_at(5.,Vector2(100.5,99.5))
	await process_frame
	await process_frame
	check(before==w.cell_report(1,1,true),"zoom e visibilidade preservam o estado")
	check(v.cells.markers.enabled,"marcadores ativos")
	await shot("06-mapa")
	v.queue_free()
	await process_frame
	await saved_experiment()
	print("XY_CELL ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
