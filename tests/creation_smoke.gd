extends SceneTree

const Scene=preload("res://scenes/universes.tscn")
var errors:=0
var menu
var out:=""
func _initialize() -> void:
	call_deferred("run")

func check(ok: bool,label: String) -> void:
	if not ok:
		errors+=1
		push_error(label)

func wait_job() -> void:
	while not menu._job.is_empty():
		await process_frame

func shot(label: String) -> void:
	if out.is_empty(): return
	await create_timer(0.32).timeout
	await RenderingServer.frame_post_draw
	check(root.get_texture().get_image().save_png(out.path_join(label+".png"))==OK,"captura")

func run() -> void:
	if not OS.get_cmdline_user_args().is_empty(): out=OS.get_cmdline_user_args()[0]
	menu=Scene.instantiate()
	menu.storage_directory=ProjectSettings.globalize_path("res://../build/creation-tests/")+str(Time.get_unix_time_from_system()).replace(".","-")
	root.add_child(menu)
	current_scene=menu
	var w: XYWorld=menu._backend
	menu._create_page()
	var form=menu._screen.get_child(0)
	await process_frame
	check(form.values.cells==16777216 and form.values.volume>167 and w.world_info().is_empty(),"previsão sem geração")
	form.seed.text="425729344589"
	form.update_estimate()
	await shot("criacao")
	form.preset(0)
	form.width.text="271"
	form.width.text_changed.emit("271")
	check(form.length.text=="271","trava quadrada")
	form.preset(5)
	form.width.text="5000"
	form.update_estimate()
	check(form.create.disabled,"limite")
	form.width.text="512"
	form.length.text="1024"
	form.seed.text="18446744073709551616"
	form.update_estimate()
	check(form.create.disabled,"overflow de seed")
	form.seed.text="425729344589"
	form.depth.text="5001"
	form.update_estimate()
	check(form.create.disabled,"limite vertical")
	form.depths.select(7)
	form.depths.item_selected.emit(7)
	form.title.text="Serra do Horizonte"
	form.base.text="120"
	form.update_estimate()
	check(form.values.cells==524288 and form.values.chunks==512 and form.values.area>52.4,"retângulo")
	await shot("retangular")
	w.enable_history(true) # isolated repository, never uses the player's data
	form.submit()
	await wait_job()
	if menu._active<=0:
		push_error(menu._notice.text)
		quit(2)
		return
	var v=menu._view
	check(w.world_info().size_cells==Vector2i(512,1024) and w.world_info().accounted_depth_m==5000 and w.lab_clock().base==120,"publicação")
	menu._notice_s=0.0
	v.zoom_at(1.45,Vector2(256,512))
	v.select_at(Vector2(385.5,488.5))
	v.dock.geology()
	var profile=v.get_node("%ColumnView")
	check(profile.visible and profile.total==5000. and profile.reading.pressure>0,"perfil")
	await shot("perfil")
	profile.explore(32.,0,0)
	profile.probe(65.0)
	check(profile.zoom==32. and profile.selected==65. and profile.reading.pressure>0,"sonda")
	await shot("perfil-zoom")
	v.dock.speed(1)
	v.dock.toggle()
	await create_timer(.85).timeout
	w.lab_clock()
	v.dock.toggle()
	check(menu._start_save("manual"),"salvar após executar")
	await wait_job()
	var id:int=menu._active
	menu._load(id,0)
	await wait_job()
	check(w.world_info().size_cells==Vector2i(512,1024) and w.world_info().name=="Serra do Horizonte","recarga")
	var est:=w.estimate_world("425729344589",Vector2i(512,1024),5000,120)
	check(est.samples>=4 and est.peak>est.ram,"calibração separada")
	menu._finish_leave("menu")
	menu._create_page()
	menu._screen.get_child(0).cancel.pressed.emit()
	check(menu._sidebar.visible and menu._caption.visible,"cancelar")
	if not errors: print("XY_SMOKE PASS")
	quit(1 if errors else 0)
