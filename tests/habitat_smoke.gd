extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var out:=""
var failures:=0
func _initialize() -> void:
	call_deferred("run")

func check(value: bool,what: String) -> void:
	if not value:
		push_error(what)
		failures+=1

func capture(name: String) -> void:
	await create_timer(.35).timeout
	await RenderingServer.frame_post_draw
	check(root.get_texture().get_image().save_png(out.path_join(name+".png"))==OK,"captura")

func survey(w: XYWorld,seed_text: String,side: int) -> void:
	for strict in [false,true]:
		var result:=w.habitat_totals(strict)
		result["seed"]=seed_text
		result["tick"]=w.lab_clock().tick
		result["profile"]="solo" if strict else "fisico"
		check((result.compatible+result.incompatible+result.unknown)*1024==side*side,"regiões")
		print("XY_HABITAT ",JSON.stringify(result))

func run() -> void:
	if OS.get_cmdline_user_args().size(): out=OS.get_cmdline_user_args()[0]
	for seed_text: String in ["425729344589","1739","832173"]:
		var v=Scene.instantiate()
		v.managed_mode=true
		root.add_child(v)
		current_scene=v
		var w: XYWorld=v._world
		var side:=256 if out.is_empty() else 4096
		check(w.create_configured_world(seed_text,Vector2i(side,side),32,10,20).is_empty(),"mundo")
		v._publish_world()
		check(w.world_info().metres_per_cell==10 and w.world_info().accounted_depth_m==20,"escala")
		var p:=Vector2i(side/2,side/2)
		v.select_at(Vector2(p))
		survey(w,seed_text,side)
		check(not w.climate_info(p).observed and w.climate_info(p).aridity<0,"sem amostras")
		check(w.lab_run_until(36000 if not out.is_empty() else 1200,100),"iniciar")
		while w.lab_clock().state=="running":
			await process_frame
		check(w.lab_clock().tick==(36000 if not out.is_empty() else 1200),"tick")
		survey(w,seed_text,side)
		v.dock.open("habitat")
		for mode in [56,57]:
			v._change_mode(mode)
			await process_frame
			check(w.environment_map(mode).pixels.size()==side*side/256,"mapa")
			check(v._thermal_cell.text.contains("Líquido"),"inspeção")
			var e:=w.habitat_info(p,mode==57)
			check(e.seconds>0 and e.gas.size()==5 and e.available.size()==10,"diagnóstico")
			if not out.is_empty() and (mode==56 or seed_text=="425729344589"):
				await capture("potencial-"+seed_text+"-"+str(mode))
		if not out.is_empty() and seed_text=="425729344589":
			for k: String in ["water","climate","soil","biome"]:
				v.dock.open(k)
				if k=="climate": v._change_mode(46)
				await capture("mapa-"+k)
		# Choose a low point for the controlled test only after both surveys.
		var bottom:=1.e10
		for j in 32:
			for i in 32:
				var cell:=Vector2i(i,j)
				var h: float=w.water_info(cell,false).terrain
				if h<bottom:
					p=cell
					bottom=h
		var saved:=w.water_revision()
		check(w.water_command(p,"water",1.e10,0,0) and w.water_revision()!=saved,"mudança hídrica")
		check(w.water_info(p,false).local_depth>0,"inundação local")
		v._change_mode(0)
		v._camera.position=Vector2(p)
		v.zoom_at(18,Vector2(p))
		for i in 12: await process_frame
		check(v._terrain._water_revision==w.water_revision(),"visual")
		v.queue_free()
		await process_frame
	print("XY_SMOKE ","PASS" if failures==0 else "FAIL")
	quit(0 if failures==0 else 1)
