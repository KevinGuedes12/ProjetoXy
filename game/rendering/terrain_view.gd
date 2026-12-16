extends Node2D

const TERRAIN_SHADER = preload("res://rendering/geography.gdshader")
const MAX_VISIBLE_CHUNKS := 96
const CHUNKS_PER_FRAME := 8
const OVERVIEW_SIDE := 384
const INTERMEDIATE_SCALE := 4
const ACTIVE_TEMPERATURE := 16
const THERMAL_CAPACITY := 19
const EMISSION := 23

var _world: XYWorld
var _chunk_side := 32
var _dimensions := Vector2i.ZERO
var _overview: ImageTexture
var _padding := Vector2.ONE
var _visible := Rect2i()
var _tiles := {}
# Bounded reuse across zoom transitions and short trips back over a border.
var _recent := {}
var _lod := 0
var _mode := 0
const BIOMES := 55
var vegetation := true
var _biome_revision := -1
var _water_revision := -1
var _overview_dirty := false
var _stale := {}
var _shader := ShaderMaterial.new()
var _selection := Line2D.new()
var _thermal_tiles: Array = []


func _ready() -> void:
	_shader.shader = TERRAIN_SHADER
	material = _shader
	_selection.width = 0.15
	_selection.default_color = Color(1.0, 0.91, 0.65)
	_selection.points = PackedVector2Array([Vector2.ZERO, Vector2.RIGHT, Vector2.ONE, Vector2.DOWN])
	_selection.closed = true
	_selection.hide()
	add_child(_selection)


func set_world(world: XYWorld, info: Dictionary) -> void:
	_world = world
	_dimensions = info.size_cells
	_chunk_side = info.chunk_side
	_shader.set_shader_parameter("chunk_side", float(_chunk_side))
	_selection.hide()
	_refresh_map()


func lighting(sky: Dictionary, darken: bool) -> void:
	_shader.set_shader_parameter("sun", sky.sun)
	_shader.set_shader_parameter("solar_beam", sky.beam)
	_shader.set_shader_parameter("night_shading", darken)


func set_mode(mode: int) -> void:
	if mode == _mode:
		return
	_mode = mode
	_refresh_map()


func set_vegetation(enabled: bool) -> void:
	vegetation = enabled
	_shader.set_shader_parameter("vegetation_on", enabled)
	if _mode == 0:
		_refresh_map()


func _refresh_map() -> void:
	_shader.set_shader_parameter("map_mode", _mode)
	_tiles.clear()
	_stale.clear()
	_recent.clear()
	_thermal_tiles.clear()
	_visible = Rect2i()
	_lod = 0
	if _world != null:
		if _mode >= 24 and _mode != BIOMES:
			refresh_thermal()
			return
		_biome_revision = _world.biome_revision()
		_water_revision = _world.water_revision()
		_overview_dirty = false
		_padding = Vector2.ONE
		var ratio := minf(1.0, float(OVERVIEW_SIDE) / maxi(_dimensions.x, _dimensions.y))
		var size := Vector2i(Vector2(_dimensions) * ratio).max(Vector2i.ONE)
		_overview = _texture(Vector2i.ZERO, _dimensions, size)
		refresh_thermal()
	queue_redraw()


func select_cell(cell: Vector2i) -> void:
	_selection.position = Vector2(cell)
	_selection.show()


func rendered_chunks() -> int:
	return _tiles.size() if _lod == 1 else 0


func rendered_tiles() -> int:
	return _tiles.size()


func detail_level() -> int:
	return _lod


func _visible_tiles(view: Rect2, scale: int) -> Rect2i:
	var side := _chunk_side * scale
	var grid := Vector2i((Vector2(_dimensions) / side).ceil())
	var first := Vector2i((view.position / side).floor()).clamp(Vector2i.ZERO, grid)
	var last := Vector2i((view.end / side).ceil()).clamp(first, grid)
	return Rect2i(first, last - first)


func update_visible(view: Rect2) -> void:
	if _world == null or (_mode >= 24 and _mode != BIOMES) or _mode in [ACTIVE_TEMPERATURE, THERMAL_CAPACITY, EMISSION]:
		return
	var lod := 1
	var visible := _visible_tiles(view, lod)
	if visible.get_area() > MAX_VISIBLE_CHUNKS:
		lod = INTERMEDIATE_SCALE
		visible = _visible_tiles(view, lod)
	if visible.get_area() > MAX_VISIBLE_CHUNKS:
		lod = 0
		visible = Rect2i()
	if _overview_dirty and lod==0:
		_overview=_texture(Vector2i.ZERO,_dimensions,Vector2i(_overview.get_size()))
		_overview_dirty=false
		queue_redraw()
	var painted := _mode == 0 and vegetation
	if _lod != lod:
		for old in _stale: _tiles.erase(old)
		_stale.clear()
		if lod == 0:
			_recent.clear()
		elif _lod == 1 and painted:
			_recent.merge(_tiles)
		_tiles.clear()
		_lod = lod
		queue_redraw()
	if _visible != visible:
		_visible = visible
		for key: Vector2i in _tiles.keys():
			if not visible.has_point(key):
				if painted and lod == 1 and not _stale.has(key):
					_recent[key] = _tiles[key]
				_tiles.erase(key)
				_stale.erase(key)
		if painted and lod == 1:
			for key: Vector2i in _recent.keys():
				if visible.has_point(key):
					_tiles[key] = _recent[key]
					_recent.erase(key)
		queue_redraw()
	if _tiles.size() == visible.get_area() and _stale.is_empty():
		return
	var added := 0
	var started := Time.get_ticks_usec()
	var tile_side := _chunk_side * lod
	for y in range(visible.position.y, visible.end.y):
		for x in range(visible.position.x, visible.end.x):
			var key := Vector2i(x, y)
			if _tiles.has(key) and not _stale.has(key):
				continue
			var origin := key * tile_side
			var extent := (_dimensions - origin).min(Vector2i.ONE * tile_side)
			var resolution := Vector2i((Vector2(extent) / lod).ceil())
			if lod == 1 and _mode == 0 and vegetation and maxi(extent.x,extent.y) <= 32:
				resolution = extent * 16
			if not _tiles.has(key) and painted and lod == 1 and _tiles.size() + _recent.size() >= MAX_VISIBLE_CHUNKS:
				_recent.erase(_recent.keys()[0])
			var texture := _texture(origin, extent, resolution)
			if texture == null:
				continue
			_stale.erase(key)
			_tiles[key] = [texture, Rect2(Vector2(origin), Vector2(extent))]
			added += 1
			queue_redraw()
			if added == CHUNKS_PER_FRAME or (painted and Time.get_ticks_usec() - started >= 3000):
				return


func _draw() -> void:
	if _overview == null:
		return
	draw_texture_rect_region(_overview, Rect2(Vector2.ZERO, Vector2(_dimensions)),
		Rect2(Vector2.ZERO, Vector2(_overview.get_size()) * _padding))
	for tile: Array in _tiles.values():
		draw_texture_rect(tile[0], tile[1], false)
	for tile: Array in _thermal_tiles:
		draw_texture_rect(tile[0], tile[1], false)
		if _mode in [ACTIVE_TEMPERATURE, THERMAL_CAPACITY, EMISSION]:
			draw_rect(tile[1], Color("#d5efce"), false, 1.0 / maxf(get_global_transform_with_canvas().get_scale().x, 0.01))


func refresh_thermal() -> void:
	if _world != null and _mode in [BIOMES,0]:
		var revision := _world.biome_revision()
		var water := _world.water_revision() if _mode==0 else _water_revision
		if _biome_revision!=revision or _water_revision!=water:
			_biome_revision=revision
			_water_revision=water
			_recent.clear()
			_overview_dirty=true
			for key in _tiles: _stale[key]=true
		return
	if _world == null or (_mode != ACTIVE_TEMPERATURE and _mode < THERMAL_CAPACITY):
		return
	_thermal_tiles.clear()
	if _mode >= 24 and _mode != BIOMES:
		var data := _world.environment_map(_mode)
		if data.is_empty():
			return
		var shape: Vector2i = data.size
		_padding = Vector2(_dimensions) / (Vector2(shape) * data.side)
		_shader.set_shader_parameter("region_side", float(data.side))
		_overview = ImageTexture.create_from_image(Image.create_from_data(
			shape.x, shape.y, false, Image.FORMAT_RGBA8, data.pixels))
		queue_redraw()
		return
	for tile: Dictionary in _world.regional_tiles(_mode):
		var size: Vector2i = tile.size
		var texture := ImageTexture.create_from_image(Image.create_from_data(
			size.x, size.y, false, Image.FORMAT_RGBA8, tile.pixels))
		_thermal_tiles.append([texture, Rect2(Vector2(tile.origin), Vector2(size))])
	queue_redraw()


func _texture(origin: Vector2i, extent: Vector2i, size: Vector2i) -> ImageTexture:
	var pixels: PackedByteArray
	if _mode == BIOMES or (_mode == 0 and vegetation):
		pixels = _world.landscape_pixels(origin, extent, size, _mode == BIOMES)
	else:
		pixels = _world.map_pixels(origin, extent, size, _mode)
	if pixels.size() != 4 * size.x * size.y:
		return null
	return ImageTexture.create_from_image(Image.create_from_data(size.x, size.y, false, Image.FORMAT_RGBA8, pixels))
