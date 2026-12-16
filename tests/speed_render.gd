extends SceneTree
const Scene=preload("res://scenes/world.tscn")
var folder: String
var v
var w: XYWorld
var extended:=false

func _initialize() -> void:
	call_deferred("run")

func stamp(label: String) -> void:
	var f:=FileAccess.open(folder.path_join("game-phase.txt"),FileAccess.WRITE)
	f.store_line(label)

func run() -> void:
	folder=OS.get_cmdline_user_args()[0]
	extended=OS.get_cmdline_user_args().has("speed142")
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
	if not extended and w.has_method("time_base"): w.call("time_base",1)
	for j in 4:
		if not w.thermal_activate(Vector2i(2048+j*32,2048)):
			quit(2)
			return
	v._camera.position=Vector2(2568,3720)
	v.zoom_at(12,v._camera.position)
	await create_timer(1).timeout
	for r: int in [1,2,4,10,50,100]:
		await measure(r)
	if extended: await measure(0)
	print("XY_SMOKE PASS")
	quit()

func measure(rate: int) -> void:
	if rate: v.dock.speed(rate)
	else: v.dock.toggle_turbo()
	v.dock.toggle()
	await create_timer(0.8).timeout
	stamp(str(rate))
	w.profile(true)
	var before:=w.lab_clock()
	var begin:=Time.get_ticks_usec()
	var last:=begin
	var lengths:=PackedFloat64Array()
	var latencies:=PackedFloat64Array()
	var peak:=0
	var probe:=0
	var limit:=12000000 if rate==1 else 7000000
	while last-begin<limit:
		if last-begin>=probe:
			var a:=Time.get_ticks_usec()
			v.dock.sync()
			var c:=w.lab_clock()
			latencies.append((Time.get_ticks_usec()-a)/1000.)
			peak=maxi(peak,c.pending)
			probe+=200000
		await process_frame
		var now:=Time.get_ticks_usec()
		lengths.append((now-last)/1000.)
		last=now
	var t:=Time.get_ticks_usec()
	v.dock.toggle()
	var end:=Time.get_ticks_usec()
	var after:=w.lab_clock()
	stamp("interval")
	var costs:=w.module_times()
	w.profile(false)
	if extended:
		for field: String in ["sleeping","stable","active","critical","base","turbo"]:
			costs[field]=after[field]
		costs["tick_initial"]=before.tick
		costs["tick_final"]=after.tick
	lengths.sort()
	latencies.sort()
	var percent:=ceili(lengths.size()*.01)
	var total:=0.0
	for k in percent: total+=lengths[-k-1]
	var seconds:=(end-begin)/1e6
	var hz: float=(after.tick-before.tick)/seconds
	print("XY_SPEED ",JSON.stringify({"rate":rate,"seconds":seconds,"fps":lengths.size()*1e6/(last-begin),
		"low":1000.*percent/total,"p99_ms":lengths[ceili(.99*lengths.size())-1],"max_ms":lengths[-1],
		"ticks_s":hz,"effective":hz/60.,"max_pending":peak,"pending":after.pending,
		"limited_s":after.throttled_s-before.throttled_s,"pause_ms":(end-t)/1000.,
		"refresh_max_ms":latencies[-1],"refresh_p95_ms":latencies[ceili(latencies.size()*.95)-1],
		"cost":costs}))
