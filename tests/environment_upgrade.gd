extends SceneTree

func _initialize() -> void:
	call_deferred("_run")

func _run() -> void:
	var world := XYWorld.new()
	var args := OS.get_cmdline_user_args()
	var folder := args[0]
	var tick := int(args[1])
	var where := Vector2i(2048,2048)
	if not world.storage_open(folder).is_empty() or not world.storage_begin("load", 1, 2, "", "", PackedByteArray()).is_empty():
		quit(1)
		return
	var completion := await _wait(world)
	if completion.state != "ready" or world.world_info().seed != "425729344589" or world.lab_clock().tick != tick or world.thermal_statistics().regions != 4 or world.solar_info().incident_j <= 0 or world.water_info(where,false).steps != 0:
		push_error("Falha na restauração completa do arquivo legado.")
		quit(2)
		return
	var air := world.air_info(where,false)
	var water := world.water_info(where,true)
	if absf(water.map_water-water.initial)>1e-10*water.initial or (tick != 1492 and (air.steps<=0 or world.chemistry_ids().size()!=100)):
		quit(5)
		return
	for i in 600:
		world.lab_control("step")
	var before := world.water_info(where,false)
	if before.steps!=1 or not world.storage_begin("manual", 1, 0, "", "", PackedByteArray()).is_empty():
		quit(3)
		return
	completion = await _wait(world)
	if completion.state != "ready" or completion.revision.number != 3:
		quit(4)
		return
	if not world.storage_begin("load",1,completion.revision.id,"","",PackedByteArray()).is_empty():
		quit(6)
		return
	completion=await _wait(world)
	if completion.state!="ready" or world.water_info(where,false)!=before or world.lab_clock().tick!=tick+600:
		quit(7)
		return
	print("XY_LEGACY PASS seed=425729344589 tick=",tick," nova=3 regions=4 solar=true air_steps=",air.steps," initial_kg=",water.initial)
	quit()

func _wait(world: XYWorld) -> Dictionary:
	var result := world.storage_poll()
	while result.state == "running":
		await process_frame
		result = world.storage_poll()
	return result
