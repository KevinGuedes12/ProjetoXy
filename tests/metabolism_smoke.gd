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
	menu.storage_directory=ProjectSettings.globalize_path("res://../build/metabolic-tests/")+str(Time.get_unix_time_from_system()).replace(".","-")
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
	lab.tabs.current_tab=3
	lab.metabolic.prepare()
	for i in 32: lab.command("step")
	var saved:=backend.cell_report(1,1,true)
	check(saved.history.size()>1 and saved.made>0,"produção antes de salvar")
	check(menu._start_save("manual"),"salvar pelo menu")
	while not menu._job.is_empty(): await process_frame
	var revision: int=backend.storage_revisions(identifier).rows[0].id
	lab.single()
	check(backend.cell_report(1,1,true).made>saved.made,"avançar após salvar")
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
	panel.tabs.current_tab=3
	var net=panel.metabolic
	check(net.switches.size()==17,"vias")
	net.prepare()
	check(panel.id==1 and panel.last.made==0,"início")
	for i in 240: panel.command("step")
	panel.refresh()
	var d: Dictionary=panel.last
	check(d.history.size()==48 and d.path_flux[0].rate>0 and d.made>0 and d.used>0 and d.o2_in>0,"fluxos e histórico")
	await shot("01-metabolismo")
	net.presets.select(1)
	net.prepare()
	for i in 160: panel.command("step")
	panel.refresh()
	check(panel.last.path_flux[1].mol>0 and panel.last.path_flux[3].mol==0,"fermentação")
	net.section.select(1)
	panel.refresh()
	await shot("02-fluxos")
	net.section.select(3)
	net.compare.value=1
	panel.refresh()
	check(net.details.text.contains("Célula 1") and net.details.text.contains("Célula 2"),"comparação")
	await shot("03-comparacao")
	net.section.select(2)
	net.switches[0].button_pressed=false
	net.apply_net()
	panel.single()
	check(panel.last.path_flux[0].rate==0,"desligar via")
	await shot("04-vias")
	net.modes.select(1)
	net.set_group()
	net.apply_net()
	check(panel.last.mask==131071,"aplicar vias")
	net.presets.select(2)
	net.prepare()
	for i in 36: panel.command("step")
	panel.refresh()
	check(panel.last.grown>0 and w.cell_report(3,3,true).valid,"anabolismo")
	panel.demo(2)
	net.prepare_pool()
	check(panel.last.inner.size()>6,"preparar cofatores")
	panel.play()
	await process_frame
	panel.pause()
	w.lab_control("pause")
	for dims in [Vector2i(1152,768),Vector2i(800,600),Vector2i(540,480)]:
		root.size=dims
		await process_frame
		await process_frame
		panel.arrange()
		var rect: Rect2=panel.get_global_rect()
		check(rect.end.x<=dims.x+1 and rect.end.y<=dims.y+1,"layout")
	v.queue_free()
	await process_frame
	await saved_experiment()
	print("XY_METABOLISM ", "PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
