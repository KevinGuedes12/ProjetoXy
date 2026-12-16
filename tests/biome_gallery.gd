extends SceneTree
const Scene = preload("res://scenes/world.tscn")

func _initialize() -> void:
	call_deferred("show_maps")

func shot(view, label: String, mode: int, at: Vector2, level: int, panel: bool=false) -> void:
	view.get_node("HUD").visible=panel
	view._change_mode(mode)
	view.reset_camera()
	if level>0:
		view._camera.position=at
		view.zoom_at(level,at)
	for i in 28:
		await process_frame
	await RenderingServer.frame_post_draw
	print("XY_SHOT ",label," ",at," ",view._world.biome_info(Vector2i(at)).name)
	if root.get_texture().get_image().save_png(OS.get_cmdline_user_args()[0].path_join(label+".png"))!=OK:
		push_error("Captura")
		quit(2)

func show_maps() -> void:
	for seed_text: String in ["425729344589","1739"]:
		var v=Scene.instantiate()
		v.managed_mode=true
		root.add_child(v)
		current_scene=v
		var w: XYWorld=v._world
		if not w.create_configured_world(seed_text,Vector2i(4096,4096),32,10).is_empty():
			quit(1)
			return
		v._publish_world()
		v.get_node("%Night").button_pressed=false
		var canopy := -1.0
		var grass := -1.0
		var trees := Vector2i.ZERO
		var meadow := Vector2i.ZERO
		var counts := {}
		var spots := {}
		for y in range(72,4032,32):
			for x in range(72,4032,32):
				var p := Vector2i(x,y)
				var b:=w.biome_info(p)
				counts[b.name]=counts.get(b.name,0)+1
				if b.kind==13: continue
				if b.kind in [0,3,4,5,6,11] and not spots.has(b.kind):
					spots[b.kind]=p
				if b.canopy<canopy*0.6 and b.cover<grass*0.6: continue
				var green := 0.0
				var tall := 0.0
				var wet := 0
				for i in [-20,0,20]:
					for j in [-14,0,14]:
						var n:=w.biome_info(p+Vector2i(i,j))
						if n.kind==13: wet+=1
						else:
							green+=n.cover
							tall+=n.canopy
				var f := tall/9.0+0.14*minf(1,wet)
				if f>canopy:
					canopy=f
					trees=p
				var g := (green-tall)/9.0
				if g>grass:
					grass=g
					meadow=p
		print("XY_SEED ",seed_text," ",counts," scores ",canopy," ",grass)
		var main := seed_text=="425729344589"
		var slug := "a-" if main else "b-"
		v.select_at(trees)
		await shot(v,slug+"biomas",55,trees,0,true)
		await shot(v,slug+"natural",0,trees,0,true)
		v._terrain._selection.hide()
		await shot(v,slug+"arvores",0,trees,18)
		await shot(v,slug+"clareira",0,meadow,18)
		for k in ([0,6,11] if main else [4,5]):
			if spots.has(k):
				await shot(v,slug+"ambiente-"+str(k),0,spots[k],18)
		if main:
			await shot(v,slug+"regional",0,trees,2)
			await shot(v,slug+"medio",0,trees,8)
			v.get_node("%Vegetation").button_pressed=false
			await shot(v,slug+"sem",0,trees,18)
		v.queue_free()
		await process_frame
	print("XY_SMOKE PASS")
	quit()
