extends Node2D

const VELOCITY := Color("#75e7da")
const FORCE := Color("#ff9d65")
const BODY := Color("#ffe29d")

var markers: Array = []
var selected: Dictionary = {}
var metres_per_cell := 10.0
var zoom := 1.0


func display(visible_bodies: Array, reading: Dictionary, scale_m: float, camera_zoom: float) -> void:
	markers = visible_bodies
	selected = reading
	metres_per_cell = scale_m
	zoom = camera_zoom
	queue_redraw()


func pick(cell_position: Vector2, camera_zoom: float) -> int:
	var closest := 13.0 / camera_zoom
	var id := 0
	for marker: Array in markers:
		var p: Vector3 = marker[1]
		var distance_to_body := cell_position.distance_to(Vector2(p.x, p.y) / metres_per_cell)
		if distance_to_body < closest:
			closest = distance_to_body
			id = marker[0]
	return id


func _draw() -> void:
	var pixel := 1.0 / zoom
	for marker: Array in markers:
		var p: Vector3 = marker[1]
		var center := Vector2(p.x, p.y) / metres_per_cell
		draw_rect(Rect2(center + Vector2(-5, -3) * pixel, Vector2(10, 7) * pixel), Color("#28291fcc"))
		draw_rect(Rect2(center - Vector2(3, 5) * pixel, Vector2(6, 6) * pixel), BODY)
		draw_rect(Rect2(center - Vector2(3, 5) * pixel, Vector2(6, 2) * pixel), Color("#fff6cf"))
	if selected.is_empty():
		return
	var p: Vector3 = selected.position
	var center := Vector2(p.x, p.y) / metres_per_cell
	draw_rect(Rect2(center - Vector2(7, 8) * pixel, Vector2(14, 14) * pixel), BODY, false, pixel)
	_arrow(center, selected.velocity, 3.5, VELOCITY, pixel)
	_arrow(center, selected.force, 0.25, FORCE, pixel)


func _arrow(origin: Vector2, vector: Vector3, scale: float, color: Color, pixel: float) -> void:
	var arrow := (Vector2(vector.x, vector.y) * scale).limit_length(80.0)
	if arrow.length_squared() < 1.0:
		return
	var end := origin + arrow * pixel
	var back := arrow.normalized() * 6.0 * pixel
	draw_line(origin, end, color, pixel * 2.0)
	draw_set_transform(end)
	draw_colored_polygon(PackedVector2Array([Vector2.ZERO, -back + back.orthogonal() * 0.45,
		-back - back.orthogonal() * 0.45]), color)
	draw_set_transform(Vector2.ZERO)
