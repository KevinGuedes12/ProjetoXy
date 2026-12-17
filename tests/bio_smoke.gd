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
	menu.storage_directory=ProjectSettings.globalize_path("res://../build/bio-tests/")+str(Time.get_unix_time_from_system()).replace(".","-")
	root.add_child(menu)
	current_scene=menu
	var backend: XYWorld=menu._backend
	check(backend.create_configured_world("425729344589",Vector2i(64,64),32,10).is_empty(),"ensaio separado")
	check(menu._begin("initial",0,0,"Teste controlado",""),"novo universo")
	while not menu._job.is_empty(): await process_frame
	var identifier: int=menu._active
	check(identifier>0,"universo publicado")
	menu._view.dock.open("bio")
	var lab=menu._view.bio
	lab.demo()
	lab.single()
	var saved:=backend.bio_report(1,3,Vector2i(-1,-1),true)
	check(saved.produced>0,"produção antes de salvar")
	check(menu._start_save("manual"),"salvar pelo menu")
	while not menu._job.is_empty(): await process_frame
	var revision: int=backend.storage_revisions(identifier).rows[0].id
	lab.single()
	check(backend.bio_report(1,3,Vector2i(-1,-1),true).produced>saved.produced,"avançar após salvar")
	menu._load(identifier,revision)
	while not menu._job.is_empty(): await process_frame
	menu._view.dock.open("bio")
	check(menu._view.bio.selected==1 and backend.bio_report(1,3,Vector2i(-1,-1),true)==saved,"restauração pelo menu")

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
	v.dock.open("bio")
	var panel=v.bio
	check(panel.visible and panel.last.count==0 and panel.rules.size()==21,"abertura")
	panel.demo()
	panel.speed.select(3)
	panel.play()
	while w.lab_clock().tick<900 and w.lab_clock().state=="running":
		await process_frame
	panel.pause()
	w.lab_control("pause")
	panel.refresh()
	check(panel.last.produced>0 and panel.data.text.contains("Lactato"),"via sem oxigênio")
	check(not panel.last.running,"pausa")
	await shot("01-rede")
	panel.tabs.current_tab=1
	await process_frame
	check(panel.last.valid and panel.last.max_error<1.e-10,"conservação")
	await shot("02-balanco")
	panel.create_vessel()
	check(panel.selected==2,"segundo frasco")
	panel.paths.select(0)
	panel.single()
	check(panel.last.reason=="Falta reagente","limitação")
	panel.reagents.select(panel.reagents.get_item_index(162))
	panel.describe()
	panel.add_reagent()
	panel.single()
	check(panel.last.used>0 and panel.last.heat>0,"hidrólise")
	panel.target.value=1
	panel.volts.value=15
	panel.link()
	check(panel.last.links.size()==1,"transporte")
	v._clicked_cell=Vector2i(40,32)
	panel.dose.value=.25
	panel.deposit()
	check(panel.last.site.size()==1,"amostra")
	await shot("03-amostra")
	for dims in [Vector2i(1152,768),Vector2i(800,600),Vector2i(540,480)]:
		root.size=dims
		await process_frame
		await process_frame
		panel.arrange()
		var rect: Rect2=panel.get_global_rect()
		check(rect.position.x>=0 and rect.position.y>=0 and rect.end.x<=dims.x and rect.end.y<=v.dock.position.y,"dimensões %s %s"%[dims,rect])
	v.dock.open("bio")
	check(not panel.visible,"fechar")
	root.size=Vector2i(1152,768)
	v.queue_free()
	await process_frame
	await saved_experiment()
	print("XY_BIO ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
