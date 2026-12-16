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

func key(code: Key) -> void:
	var ev:=InputEventKey.new()
	ev.keycode=code
	ev.pressed=true
	Input.parse_input_event(ev)
	await process_frame
	ev=InputEventKey.new()
	ev.keycode=code
	Input.parse_input_event(ev)
	await process_frame

func run() -> void:
	if not OS.get_cmdline_user_args().is_empty(): out=OS.get_cmdline_user_args()[0]
	menu=Scene.instantiate()
	menu.storage_directory=ProjectSettings.globalize_path("res://../build/dock-tests/")+str(Time.get_unix_time_from_system()).replace(".","-")
	root.add_child(menu)
	current_scene=menu
	var w: XYWorld=menu._backend
	var side:=256 if out.is_empty() else 4096
	check(w.create_configured_world("425729344589",Vector2i(side,side),32,10).is_empty(),"gerar")
	menu._begin("initial",0,0,"Bacia do Sul","",menu._thumbnail())
	await wait_job()
	var id: int=menu._active
	check(id>0 and w.lab_clock().state=="paused","pausa inicial")
	var v=menu._view
	var d=v.dock
	if side>256:
		menu._notice_s=0
		v._camera.position=Vector2(2568,3720)
		v.zoom_at(13,v._camera.position)
		await shot("barra")
	for r in [1,2,4,10,50,100]:
		d.speeds[r].pressed.emit()
		check(w.lab_clock().rate==r and w.lab_clock().state=="paused" and d.speeds[r].button_pressed,"velocidade")
	d.speed(4)
	var field:=LineEdit.new()
	d.add_child(field)
	field.grab_focus()
	await key(KEY_SPACE)
	check(w.lab_clock().state=="paused","campo de texto")
	field.release_focus()
	field.queue_free()
	await key(KEY_SPACE)
	await create_timer(0.12).timeout
	check(w.lab_clock().state=="running" and w.lab_clock().tick>0,"espaço")
	await key(KEY_ESCAPE)
	var tick: int=w.lab_clock().tick
	await create_timer(0.12).timeout
	check(w.lab_clock().state=="paused" and w.lab_clock().tick==tick and menu._menu.visible,"esc")
	await shot("pausa")
	await key(KEY_ESCAPE)
	check(w.lab_clock().state=="running","retomar")
	d.play.pressed.emit()
	d.nav.menu.pressed.emit()
	check(menu._menu.visible and w.lab_clock().state=="paused","botão menu")
	menu._resume()
	check(w.lab_clock().state=="paused","pausa preservada")
	v.select_at(v._camera.position)
	for k in ["world","maps","cell","stats","lab","air","water","climate","soil","biome","perf"]:
		d.open(k)
		await process_frame
		await process_frame
		check(d.current==k and int(d.panel.visible)+int(v._lab.visible)+int(v._stats_panel.visible)==1,"painel "+k)
		if side>256:
			await create_timer(0.12).timeout
			var drawer: Control=v._lab if v._lab.visible else v._stats_panel if v._stats_panel.visible else d.panel
			check(drawer.position.y>=0 and drawer.get_global_rect().end.y<=d.position.y,"painel dentro da janela "+k)
		if k in ["world","maps","lab","climate","soil","biome"]: await shot(k)
		d.open(k)
		check(d.current=="" and not d.panel.visible and not v._lab.visible and not v._stats_panel.visible,"recolher")
	d.nav.settings.pressed.emit()
	check(menu._menu.visible and menu._caption.text=="Configurações","configurações")
	menu._save_as_page()
	var point:=Vector2i(side/2,side/2)
	var b:=w.biome_info(point)
	menu._save_as("Ramo de teste","isolado")
	await wait_job()
	var copy: int=menu._active
	check(copy!=id and copy>0 and w.storage_revisions(id).rows.size()==1,"salvar como")
	menu._discard()
	check(menu._close_dialog.visible,"confirmar saída")
	menu._close_dialog.hide()
	menu._close_dialog.queue_free()
	menu._save_then("menu")
	check(menu._active==copy,"aguarda a gravação")
	await wait_job()
	check(menu._active==0 and w.storage_revisions(copy).rows.size()==2,"gravação validada")
	menu._load(copy,0)
	await wait_job()
	check(w.lab_clock().state=="paused" and w.lab_clock().rate==4 and b==w.biome_info(point),"restauração")
	menu._pause_menu()
	menu._save_as("X".repeat(500),"")
	await wait_job()
	check(menu._active==copy and menu._menu.visible and menu._notice.visible,"falha preserva mundo")
	# Only archive the isolated throwaway copy to force a publication failure.
	check(w.storage_admin("archive",copy,"","").is_empty(),"falha preparada na cópia")
	menu._save_then("menu")
	await wait_job()
	check(menu._active==copy and menu._view!=null and menu._after_save.is_empty() and menu._notice.visible,
		"não sai com falha ao gravar")
	for size in [Vector2i(1280,720),Vector2i(800,600),Vector2i(540,480)]:
		root.size=size
		await process_frame
		await process_frame
		var rect: Rect2=menu._view.dock.get_global_rect()
		check(rect.position.x>=0 and rect.end.x<=size.x and rect.end.y<=size.y,"barra adaptável")
	print("XY_SMOKE ","PASS" if errors==0 else "FAIL")
	quit(0 if errors==0 else 1)
