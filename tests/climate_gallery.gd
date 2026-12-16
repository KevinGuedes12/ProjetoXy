extends SceneTree
const Scene=preload("res://scenes/world.tscn")
func _initialize() -> void:
	call_deferred("show_maps")

func show_maps() -> void:
	var v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	var w: XYWorld=v._world
	if not w.create_configured_world("425729344589",Vector2i(1024,1024),32,10).is_empty():
		quit(1)
		return
	v._publish_world()
	for y in range(4,28):
		for x in range(5,27):
			var distance := Vector2((x-18.0)*0.7,(y-14.0)+0.5*(x-18.0)).length()
			if distance < 6:
				w.air_command(Vector2i(x*32,y*32),"gas",4,1.5e7*exp(-distance*distance/24),Vector2i.ZERO)
	for i in 7200:
		w.lab_control("step")
	v.select_at(Vector2(560,464))
	for mode in [44,46,41]:
		v._change_mode(mode)
		for i in 12:
			await process_frame
		await RenderingServer.frame_post_draw
		if root.get_texture().get_image().save_png(OS.get_cmdline_user_args()[0].path_join("clima-%d.png"%mode))!=OK:
			quit(2)
			return
	print("XY_SMOKE PASS")
	quit()
