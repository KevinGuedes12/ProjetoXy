extends Control

const SERIES_COLORS := [Color("#83dccd"), Color("#ffc785"), Color("#c9a9ef")]

var _samples: Array = []
var _names: Array = []
var _unit := ""
var time_unit := "s simulados"
var empty_message := "Execute o relógio por pelo menos dois passos térmicos."


func display(samples: Array, names: Array, unit: String) -> void:
	_samples = samples
	_names = names
	_unit = unit
	queue_redraw()


func _draw() -> void:
	var area := Rect2(76, 23, size.x - 89, size.y - 51)
	if area.size.x <= 0 or area.size.y <= 0:
		return
	draw_rect(Rect2(Vector2.ZERO, size), Color("#121b1b"))
	var font := ThemeDB.fallback_font
	if _samples.size() < 2:
		draw_string(font, Vector2(12, 31), empty_message, HORIZONTAL_ALIGNMENT_LEFT, -1, 13)
		return
	var first: float = _samples.front()[0]
	var elapsed: float = maxf(0.001, _samples.back()[0] - first)
	var low := INF
	var high := -INF
	for sample: Array in _samples:
		for i in range(1, sample.size()):
			if sample[i] == null:
				continue
			low = minf(low, float(sample[i]))
			high = maxf(high, float(sample[i]))
	if not is_finite(low):
		draw_string(font, Vector2(12, 31), "Sem leituras para o gráfico selecionado.", HORIZONTAL_ALIGNMENT_LEFT, -1, 13)
		return
	if high == low:
		var padding := maxf(0.001, absf(high) * 0.05)
		high += padding
		low -= padding
	var spread := (high - low) / 2.0
	var decimals := clampi(-floori(log(spread) / log(10.0)), 2, 9)
	for i in 3:
		var y := area.position.y + area.size.y * i / 2.0
		draw_line(Vector2(area.position.x, y), Vector2(area.end.x, y), Color("#354441"))
		var value := lerpf(high, low, i / 2.0)
		var caption := String.num(value, decimals)
		if value != 0 and (absf(value) < 0.01 or absf(value) >= 10000):
			var exponent := floori(log(absf(value)) / log(10.0))
			caption = "%.1fe%d" % [value / pow(10.0, exponent), exponent]
		draw_string(font, Vector2(4, y + 4), caption, HORIZONTAL_ALIGNMENT_LEFT, -1, 12)
	draw_string(font, Vector2(4, 15), _unit, HORIZONTAL_ALIGNMENT_LEFT, -1, 13)
	draw_string(font, Vector2(area.position.x, size.y - 8), "%.1f a %.1f %s" % [first, first + elapsed, time_unit],
		HORIZONTAL_ALIGNMENT_LEFT, -1, 13)
	for series in _names.size():
		var points := PackedVector2Array()
		for sample: Array in _samples:
			if sample[series + 1] == null:
				continue
			var x := area.position.x + area.size.x * (float(sample[0]) - first) / elapsed
			var y := area.end.y - area.size.y * (float(sample[series + 1]) - low) / (high - low)
			points.append(Vector2(x, y))
		if points.size() > 1:
			draw_polyline(points, SERIES_COLORS[series], 2.0)
