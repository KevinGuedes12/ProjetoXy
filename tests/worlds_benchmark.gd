extends SceneTree
const Scene=preload("res://scenes/world.tscn")
const SEED="425729344589"
var v
var w: XYWorld
var ram:=0.0
var samples:=0
var fps:=0.
var cpu:=0.
var costs:={}
var nap:=0
var readings:=0
func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	var args:=OS.get_cmdline_user_args()
	var out:=args[0]
	var size:=Vector2i(int(args[1]),int(args[2]))
	var depth:=int(args[3])
	var key:="%dx%dx%d"%[size.x,size.y,depth]
	v=Scene.instantiate()
	v.managed_mode=true
	root.add_child(v)
	current_scene=v
	w=v._world
	var dir:=ProjectSettings.globalize_path("res://../build/worlds143/")+key+"-"+str(Time.get_ticks_usec())
	if not w.storage_open(dir).is_empty():
		quit(2)
		return
	var est:=w.estimate_world(SEED,size,depth,60)
	var begin:=Time.get_ticks_usec()
	var error:=w.start_configured(SEED,size,depth,60,key)
	if not error.is_empty():
		push_error(error)
		quit(3)
		return
	var status:=w.poll_generation()
	while status.state=="running":
		await process_frame
		status=w.poll_generation()
	if status.state!="ready":
		push_error(str(status))
		quit(4)
		return
	var seconds:=(Time.get_ticks_usec()-begin)/1e6
	v._publish_world()
	await create_timer(.35).timeout
	var peak_gen:float=w.memory_usage().peak
	var point:=size-Vector2i.ONE
	var matter:=w.inspect_matter(point)
	var tps:=await measure(false)
	var turbo:=await measure(true)
	var c:=w.lab_clock()
	var hydraulic:=w.water_info(Vector2i.ZERO,true)
	var save:=await store("initial",0,key)
	if save.state!="ready":
		push_error(str(save))
		quit(5)
		return
	var load_est:=w.estimate_world(SEED,size,depth,60)
	begin=Time.get_ticks_usec()
	var restore:=await store("load",save.revision.world,"")
	var seconds_load:=(Time.get_ticks_usec()-begin)/1e6
	if restore.state!="ready" or w.world_info().size_cells!=size or w.world_info().accounted_depth_m!=depth or w.inspect_matter(point)!=matter or w.lab_clock().tick!=c.tick or not c.error.is_empty() or tps<=0 or turbo<=0:
		push_error(str(restore)+" ciclo de persistência ou relógio")
		quit(6)
		return
	var data:={"fps":fps,"cpu":cpu/maxi(1,readings),"modules":costs,"sleeping":nap,"links":hydraulic.links,"size":key,"seed":SEED,"est":est,"ram":ram/samples,"peak_gen":peak_gen,"peak":w.memory_usage().peak,
		"peak_est_reload":load_est.peak,"tps":tps,"turbo":turbo,"day_s":86400.0*c.hz/turbo,
		"seconds":seconds,"raw":save.revision.raw_bytes/1048576.0,"file":save.revision.bytes/1048576.0,
		"save_ms":save.revision.duration_ms,"load":seconds_load,"basins":c.sleeping+c.stable+c.active+c.critical,
		"active":c.active+c.critical,"geology_bytes":w.world_info().strata_bytes}
	var f:=FileAccess.open(out.path_join(key+".json"),FileAccess.WRITE)
	f.store_string(JSON.stringify(data,"  "))
	f.close()
	print("XY_BENCH PASS ",key)
	quit()

func store(op: String,id: int,title: String) -> Dictionary:
	var error:=w.storage_begin(op,id,0,title,"",PackedByteArray())
	if not error.is_empty(): return {"state":error}
	var state:=w.storage_poll()
	while state.state=="running":
		await process_frame
		state=w.storage_poll()
	return state

func measure(turbo: bool) -> float:
	if turbo: v.dock.toggle_turbo()
	else: v.dock.speed(1)
	v.dock.toggle()
	await create_timer(.5).timeout
	var base:={}
	if turbo:
		w.profile(true)
		base=w.module_times()
	var frames:=0
	var tick:int=w.lab_clock().tick
	var begin:=Time.get_ticks_usec()
	while Time.get_ticks_usec()-begin<3000000:
		await process_frame
		frames+=1
		if turbo:
			var value:float=w.lab_clock().cpu
			if value>=0:
				cpu+=value
				readings+=1
		else:
			ram+=w.memory_usage().ram
			samples+=1
	var last:int=w.lab_clock().tick
	var elapsed:=(Time.get_ticks_usec()-begin)/1e6
	v.dock.toggle()
	if turbo:
		costs=w.module_times()
		for key in ["processed_links","considered_links","marine_links"]:
			if costs.has(key): costs[key]-=base[key]
		nap=w.lab_clock().sleeping
		w.profile(false)
		v.dock.toggle_turbo()
	else: fps=frames/elapsed
	return (last-tick)/elapsed
