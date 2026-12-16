extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var folder: String
var v
var w: XYWorld

func _initialize() -> void:
	call_deferred("run")

func stamp(label: String) -> void:
	var f:=FileAccess.open(folder.path_join("game-phase.txt"),FileAccess.WRITE)
	f.store_line(label)

func run() -> void:
	folder=OS.get_cmdline_user_args()[0]
	Engine.max_fps=120
	v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	w=v._world
	if not w.create_configured_world("425729344589",Vector2i(4096,4096),32,10,20).is_empty():
		quit(1)
		return
	v._publish_world()
	if w.world_info().metres_per_cell!=10 or w.world_info().accounted_depth_m!=20:
		quit(4)
		return
	var prefix:=OS.get_cmdline_user_args()[1]
	v._camera.position=Vector2(2488,1303)
	v.zoom_at(5,v._camera.position)
	for seconds in [0,10,60,600,3600]:
		if seconds:
			if not w.lab_run_until(seconds*60,100):
				quit(5)
				return
			while w.lab_clock().state=="running":
				await process_frame
		if w.lab_clock().tick!=seconds*60:
			quit(6)
			return
		await create_timer(1.3).timeout
		await RenderingServer.frame_post_draw
		var path:=folder.path_join(prefix+"-"+str(seconds)+".png")
		if root.get_texture().get_image().save_png(path)!=OK:
			quit(7)
			return
		print("XY_SHORE ",seconds," ",v._camera.position," ",v._camera.zoom)
	if prefix=="v142":
		v.dock.toggle_turbo()
		v.dock.objective.text="02/01/0001 12:00:00"
		v.dock.set_deadline()
		await create_timer(2.1).timeout
		await RenderingServer.frame_post_draw
		if root.get_texture().get_image().save_png(folder.path_join("turbo.png"))!=OK:
			quit(8)
			return
		v.dock.toggle()
		v.dock.toggle_turbo()
		await create_timer(1).timeout
		if not v._terrain.visible or w.lab_clock().turbo:
			quit(9)
			return
	print("XY_SMOKE PASS")
	quit()
