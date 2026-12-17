extends Node2D

signal menu_requested(settings: bool)
const Dock = preload("res://scripts/world_dock.gd")
var dock := Dock.new()
var cells := preload("res://scripts/cell_lab.gd").new()
var bio := preload("res://scripts/bio_lab.gd").new()

const TerrainView = preload("res://rendering/terrain_view.gd")
const SolarLab = preload("res://scripts/solar_lab.gd")
const PhysicsLab = preload("res://scripts/physics_lab.gd")
const MAX_ZOOM := 18.0
const PAN_PIXELS_PER_SECOND := 600.0
const MODES := ["Mapa natural", "Altitude", "Inclinação", "Continentalidade", "Regiões montanhosas",
	"Geologia", "Materiais superficiais", "Profundidade inicial", "Drenagem", "Fronteiras dos chunks",
	"Espessura superficial", "Densidade aparente superficial", "Porosidade superficial",
	"Massa seca por célula", "Volume de água inicial", "Temperatura ambiental estimada",
	"Temperatura física ativa", "Condutividade térmica", "Calor específico", "Capacidade térmica ativa",
	"Irradiância incidente", "Irradiância absorvida", "Albedo solar", "Emissão térmica líquida",
	"Ar · temperatura", "Ar · pressão", "Ar · densidade", "Ar · umidade relativa",
	"Ar · oxigênio", "Ar · CO₂", "Ar · transporte",
	"Água · profundidade", "Água · fluxo", "Água · direção", "Água · evaporação",
	"Água · precipitação", "Solo · umidade", "Solo · saturação", "Água · gelo", "Água · solutos",
	"Clima · temperatura", "Clima · chuva acumulada", "Clima · umidade", "Tempo · circulação",
	"Tempo · nuvens", "Clima · aridez", "Tempo · saldo radiativo",
	"Solo · textura", "Solo · umidade volumétrica", "Solo · fertilidade potencial", "Solo · nutrientes",
	"Solo · pH", "Solo · permeabilidade", "Solo · poros ocupados", "Solo · erosão", "Biomas potenciais","Habitabilidade · física","Habitabilidade · solo",
	"Subsolo · água subterrânea",
	"Subsolo · saturação",
	"Solo · infiltração acumulada",
	"Rocha · intemperismo",
	"Solo · alcalinidade",
	"Disponibilidade · Carbono",
	"Disponibilidade · Hidrogênio",
	"Disponibilidade · Oxigênio",
	"Disponibilidade · Nitrogênio",
	"Disponibilidade · Fósforo",
	"Disponibilidade · Enxofre",
	"Disponibilidade · Potássio",
	"Disponibilidade · Cálcio",
	"Disponibilidade · Magnésio",
	"Disponibilidade · Ferro",
	"Carbono inorgânico dissolvido",
	"Solo · tamponamento"]
const LEGENDS := [
	"Azul · água   |   Verde · cobertura potencial",
	"Azul · abaixo do mar   |   Claro · mais alto",
	"Escuro · plano   |   Claro · mais íngreme",
	"Azul · menor continentalidade   |   Ocre · maior",
	"Escuro · baixa influência   |   Claro · cristas",
	"Rosa · granito   |   Ardósia · basalto\nCreme · calcário   |   Ocre · arenito   |   Cinza · rocha",
	"Areia · claro   |   Argila · terracota\nCascalho · cinza   |   Solo e sedimentos · castanhos",
	"Claro · raso   |   Azul escuro · profundo",
	"Laranja · drenagem potencial seca   |   Azul · água",
	"Linhas claras · limites de 32 × 32 células",
	"Escuro · 0 m   |   Claro · 4 m ou mais",
	"Azul · 1.200 kg/m³   |   Creme · 3.100 kg/m³",
	"Escuro · 0% de poros   |   Claro · 65% ou mais",
	"Escuro · menor massa seca   |   Claro · maior massa seca",
	"Água por célula · escala logarítmica até 40.000 m³",
	"Azul 250 K · laranja 320 K\nEstimativa ambiental da geração",
	"Azul 250 K · laranja 320 K\nCinza · região inativa",
	"Azul 0 · laranja 3 W/(m·K)\nReferência do sólido de superfície",
	"Azul 0 · laranja 1.000 J/(kg·K)\nReferência do sólido de superfície",
	"Azul 0 · laranja 250 MJ/K por célula padrão\nCinza · capacidade sem região ativa",
	"Azul 0 · vermelho 700 · creme 1.361 W/m²",
	"Azul 0 · vermelho 700 · creme 1.361 W/m²",
	"Azul 0 · branco 0,50 ou mais",
	"Azul 0 · laranja 600 W/m²  |  Cinza · região inativa",
	"Ar regional · azul 260 K a laranja 320 K", "Azul 70 a laranja 115 kPa",
	"Azul 0 a laranja 1,6 kg/m³", "Azul 0 a laranja 100% ou mais",
	"Fração molar · azul 18% a laranja 24%", "Fração molar · azul 0 a laranja 1.000 ppm",
	"Setas · direção do fluxo  |  Ciano · até 10⁶ kg/s (log)",
	"Média inundada por região · 0 a 100 m (log)", "Fluxo resultante · 0 a 10⁵ kg/s (log)",
	"Setas · fluxo hídrico regional até 10⁵ kg/s", "Evaporação · 0 a 1 mm/h", "Chuva · 0 a 10 mm/h",
	"Água no volume de solo · 0 a 50%", "Poros ocupados · 0 a 100%", "Fração congelada · 0 a 100%",
	"Solutos totais · 0 a 1 mol/kg de líquido",
	"Média observada ou estimativa inicial · 250 a 320 K", "Janela observada · 0 a 200 mm (log)",
	"UR média ou atual · 0 a 100%", "Fluxo atual · até 10⁶ kg/s", "Nuvens · 0 a 100%",
	"Fração evaporada · cinza sem fluxo ou histórico", "Saldo no topo · −450 a +1.050 W/m²",
	"Dominante · areia / silte / argila / cascalho", "Volume de água · 0 a 50%", "Potencial relativo · 0 a 1",
	"N, P, S, K, Ca, Mg e Fe · até 1.000 mol (log)", "pH 3 a 11 · cinza sem estimativa",
	"Permeabilidade de 10⁻²⁰ a 10⁻⁸ m²", "Saturação de 0 a 100%", "Remoção acumulada · até 10.000 kg (log)",
	"Bioma potencial · clique para inspecionar",
	"Verde · compatível   Coral · incompatível   Cinza · faltam dados",
	"Verde · compatível   Coral · incompatível   Cinza · faltam dados",
	"Reservas profundas · 0 a 1.000 kg/m² (log) · cinza sem camada",
	"Poros profundos ocupados · 0 a 100% · cinza sem camada",
	"Entrada acumulada · 0 a 1.000 kg/m² (log)",
	"Minerais acessórios alterados · 0 a 10 g/m² (log)",
	"Alcalinidade · −1 a 1 meq/kg · cinza sem pH",
	"C potencial · 0 a 1 mol/m² (log)",
	"H potencial · 0 a 100.000 mol/m² (log)",
	"O potencial · 0 a 100.000 mol/m² (log)",
	"N potencial · 0 a 10 µmol/m² (log)",
	"P potencial · 0 a 10 µmol/m² (log)",
	"S potencial · 0 a 10 µmol/m² (log)",
	"K potencial · 0 a 10 µmol/m² (log)",
	"Ca potencial · 0 a 10 µmol/m² (log)",
	"Mg potencial · 0 a 10 µmol/m² (log)",
	"Fe potencial · 0 a 10 µmol/m² (log)",
	"Carbono inorgânico nos poros · 0 a 1.000 µmol/kg",
	"Capacidade tampão · 0 a 1.000 µmol/(kg·pH)"
]
const STAGES := ["Macrogeografia", "Elevação", "Inclinação", "Hidrografia",
	"Geologia", "Superfície", "Ambiente preliminar", "Estatísticas",
	"Espessuras geológicas", "Inventário físico"]

enum DetailPage { GEOGRAPHY, TOTALS, CELL, THERMAL }

@export var initial_seed := ""
@export var managed_mode := false
@export_range(0.01, 5000.0, 0.01) var accounted_depth_m := 100.0

@onready var _terrain: TerrainView = $Terrain
@onready var _camera: Camera2D = $Camera
@onready var _seed_input: LineEdit = %SeedInput
@onready var _summary: Label = %Summary
@onready var _diagnostics: Label = %Diagnostics
@onready var _error: Label = %Error
@onready var _progress: ProgressBar = %GenerationProgress
@onready var _status: Label = %GenerationStatus
@onready var _generate: Button = %Generate
@onready var _selector: OptionButton = %MapMode
@onready var _legend: Label = %Legend
@onready var _inspector: Label = %Inspector
@onready var _stats_panel: PanelContainer = %StatsPanel
@onready var _stats_body: Label = %StatsBody
@onready var _matter_stats_body: Label = %MatterStatsBody
@onready var _matter_cell_body: Label = %MatterCellBody
@onready var _detail_tabs: Array[Button] = [%GeoTab, %TotalsTab, %CellTab, %ThermalTab]
@onready var _thermal_stats: Label = %ThermalStatsBody
@onready var _thermal_cell: Label = %ThermalCell
@onready var _scroll: ScrollContainer = %Scroll
@onready var _lab: PhysicsLab = %PhysicsLab

var _drag_mask := 0
var navigation_enabled := true
var _world := XYWorld.new()
var _info := {}
var _dimensions := Vector2.ZERO
var _clicked_cell := Vector2i(-1, -1)
var _hud_time := 0.0
var _thermal_hud_time := 0.0
var _measurement_usec := 0
var _measurement_frames := 0
var _measurement_tick := 0
var _measurement_running := false
var _measured_fps := 0.0
var _measured_ticks := 0.0
var _reported_chunks := 0
var _reported_lod := 0
var _pending_generation := false
var _detail_page: int = DetailPage.GEOGRAPHY


func _ready() -> void:
	_lab.setup($ExperimentView)
	%SolarLab.pressed.connect(func() -> void:
		if _info.is_empty():
			return
		_show_lab(true)
		_lab._tabs.current_tab = 5)
	%Vegetation.toggled.connect(func(enabled: bool) -> void:
		_terrain.set_vegetation(enabled)
		_update_legend())
	%Night.toggled.connect(func(_pressed: bool) -> void: _update_sun())
	%LabButton.toggled.connect(_show_lab)
	_generate.pressed.connect(_generate_from_field)
	%Overview.pressed.connect(reset_camera)
	%StatsButton.toggled.connect(func(open: bool) -> void: _show_detail(open, DetailPage.GEOGRAPHY))
	%MatterButton.toggled.connect(func(open: bool) -> void: _show_detail(open, DetailPage.CELL))
	for index in _detail_tabs.size():
		_detail_tabs[index].pressed.connect(_show_detail.bind(true, index))
	_seed_input.text_submitted.connect(_submit_seed)
	get_viewport().size_changed.connect(_on_viewport_resized)
	for title: String in MODES:
		_selector.add_item(title)
	_selector.item_selected.connect(_change_mode)
	$HUD.add_child(dock)
	dock.setup(self)
	$HUD.add_child(bio)
	bio.setup(self)
	$HUD.add_child(cells)
	cells.setup(self)
	_change_mode(0)
	if managed_mode:
		_seed_input.get_parent().hide()
	else:
		regenerate(initial_seed)


func regenerate(seed: String) -> bool:
	var error := _world.start_world(seed, accounted_depth_m)
	_error.text = error
	_error.visible = not error.is_empty()
	if not error.is_empty():
		return false
	_pending_generation = true
	_generate.disabled = true
	_seed_input.editable = false
	_status.text = "Preparando a geração…"
	_status.show()
	_progress.value = 0
	_progress.show()
	return true


func generation_in_progress() -> bool:
	return _pending_generation


func _poll_generation() -> void:
	var status := _world.poll_generation()
	if status.state == "running":
		var stage: int = status.stage
		_status.text = "%s · etapa %d/%d" % [STAGES[stage], stage + 1, STAGES.size()]
		_progress.value = status.fraction * 100.0
		return
	_pending_generation = false
	_generate.disabled = false
	_seed_input.editable = true
	_status.hide()
	_progress.hide()
	if status.state == "error":
		_error.text = status.error
		_error.show()
	elif status.state == "ready":
		_publish_world()


func _publish_world() -> void:
	_info = _world.world_info()
	_dimensions = Vector2(_info.size_cells)
	_clicked_cell = Vector2i(-1, -1)
	_thermal_cell.hide()
	%CellScroll.hide()
	_seed_input.text = ""
	_summary.text = (
		"Seed  %s\n%d × %d células · %.2f × %.2f km · %.2f m de profundidade\n%.2f s de geração · %.1f MiB em camadas (estim.)"
		% [
			_info.seed, _info.size_cells.x, _info.size_cells.y,
			_info.width_metres / 1000.0, _info.height_metres / 1000.0, _info.accounted_depth_m,
			_info.generation_ms / 1000.0, _info.estimated_terrain_bytes / 1048576.0
		]
	)
	_terrain.set_world(_world, _info)
	bio.hide()
	cells.reset_world()
	if dock.current in ["bio","cells"]: dock.mark("")
	_lab.set_world(_world, float(_info.metres_per_cell))
	%LabButton.disabled = false
	reset_camera()
	_measurement_usec = Time.get_ticks_usec()
	_measurement_frames = 0
	var clock := _world.lab_clock()
	_measurement_tick = int(clock.get("tick", 0))
	_measurement_running = clock.get("state") == "running"
	_measured_fps = 0.0
	_measured_ticks = 0.0
	_update_diagnostics()
	_update_sun()
	_inspector.text = "Clique no terreno para inspecionar uma célula."
	dock.sync()
	if dock.current=="world": dock.open("")


func reset_camera() -> void:
	if _info.is_empty():
		return
	_drag_mask = 0
	_camera.position = _dimensions * 0.5
	zoom_at(_fit_zoom(), _camera.position)


func zoom_at(value: float, anchor: Vector2) -> void:
	if _info.is_empty():
		return
	var minimum := _fit_zoom()
	var previous := _camera.zoom.x
	var zoom := clampf(value, minimum, maxf(minimum, MAX_ZOOM))
	_camera.position = anchor - (anchor - _camera.position) * (previous / zoom)
	_camera.zoom = Vector2.ONE * zoom
	_clamp_camera()


func pan_by(delta_in_cells: Vector2) -> void:
	_camera.position += delta_in_cells
	_clamp_camera()


func select_at(position_in_cells: Vector2) -> void:
	var cell := Vector2i(position_in_cells.floor())
	var data := _world.inspect_cell(cell)
	if data.is_empty():
		return
	_clicked_cell = cell
	_lab.select_site(position_in_cells, data, _camera.zoom.x)
	_terrain.select_cell(cell)
	var wet := "Geografia inicial · " + String(data.water)
	if data.wet:
		wet += " · %.1f m de profundidade · superfície %.1f m" % [data.depth, data.water_surface]
	var ambient := "%.1f K · umidade %.0f%% · luz %.0f%%" % [
		data.temperature_kelvin, data.moisture * 100.0, data.light * 100.0]
	if float(data.water_distance) >= 0.0:
		ambient += " · água a ~%.0f m" % data.water_distance
	_inspector.text = (
		"Célula (%d, %d) · chunk (%d, %d)\n%.1f m, %.1f m\n"
		+ "Altitude %.1f m · inclinação %.1f°\n%s\nSuperfície %s · rocha %s\n%s\nAmbiente estimado · %s"
	) % [
		cell.x, cell.y, data.chunk.x, data.chunk.y, data.x_metres, data.y_metres,
		data.elevation, data.slope, data.form, data.material, data.geology, wet, ambient
	]
	if _stats_panel.visible and _detail_page == DetailPage.CELL:
		_update_matter_cell()
	_update_thermal_cell()


func _process(delta: float) -> void:
	if _pending_generation:
		_poll_generation()
	if _info.is_empty():
		return
	if not navigation_enabled:
		return
	dock.tick(delta)
	if _terrain.visible==dock.turbo_on: _terrain.visible=not dock.turbo_on
	if dock.turbo_on: return
	_measurement_frames += 1
	var focus := get_viewport().gui_get_focus_owner()
	if navigation_enabled and not (focus is LineEdit or focus is TextEdit or focus is Range):
		var arrows := focus == null
		var direction := Vector2(
			int(Input.is_key_pressed(KEY_D) or (arrows and Input.is_key_pressed(KEY_RIGHT)))
			- int(Input.is_key_pressed(KEY_A) or (arrows and Input.is_key_pressed(KEY_LEFT))),
			int(Input.is_key_pressed(KEY_S) or (arrows and Input.is_key_pressed(KEY_DOWN)))
			- int(Input.is_key_pressed(KEY_W) or (arrows and Input.is_key_pressed(KEY_UP)))
		)
		if direction != Vector2.ZERO:
			pan_by(direction.normalized() * PAN_PIXELS_PER_SECOND * delta / _camera.zoom.x)
	var size := get_viewport_rect().size / _camera.zoom
	var area := Rect2(_camera.position - size * 0.5, size)
	_terrain.update_visible(area)
	_lab.display(delta, area, _camera.zoom.x)
	_thermal_hud_time += delta
	if _thermal_hud_time >= 0.5:
		_thermal_hud_time = 0
		_update_sun()
		_terrain.refresh_thermal()
		if _inspector.is_visible_in_tree():
			_update_thermal_cell()
		if _stats_panel.visible and _detail_page == DetailPage.THERMAL:
			_update_thermal_statistics()
	_hud_time += delta
	if _diagnostics.is_visible_in_tree() and _hud_time >= 0.5:
		_hud_time = 0.0
		_update_diagnostics()


func _input(event: InputEvent) -> void:
	if navigation_enabled and event is InputEventKey and event.pressed and not event.echo and event.keycode==KEY_SPACE:
		var focused := get_viewport().gui_get_focus_owner()
		if not (focused is LineEdit or focused is TextEdit):
			dock.toggle()
			get_viewport().set_input_as_handled()
	# A release over a Control never reaches _unhandled_input.
	if event is InputEventMouseButton and event.button_index in [MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_RIGHT]:
		_drag_mask = 0


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_WINDOW_FOCUS_OUT:
		_drag_mask = 0


func _unhandled_input(event: InputEvent) -> void:
	if dock.turbo_on or _info.is_empty() or not navigation_enabled or not event is InputEventMouse:
		return
	for panel: Control in [dock, cells, bio, $HUD/Panel, _stats_panel, _lab]:
		if panel.is_visible_in_tree() and panel.get_global_rect().has_point(event.position):
			return
	if event is InputEventMouseMotion and (_drag_mask & event.button_mask) != 0:
		pan_by(-event.relative / _camera.zoom)
	elif event is InputEventMouseButton and event.pressed:
		var focus := get_viewport().gui_get_focus_owner()
		if focus != null:
			focus.release_focus()
		var anchor: Vector2 = get_canvas_transform().affine_inverse() * event.position
		match event.button_index:
			MOUSE_BUTTON_MIDDLE, MOUSE_BUTTON_RIGHT:
				_drag_mask = MOUSE_BUTTON_MASK_MIDDLE if event.button_index == MOUSE_BUTTON_MIDDLE else MOUSE_BUTTON_MASK_RIGHT
			MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN:
				var amount: float = event.factor if event.factor > 0 else 1.0
				zoom_at(_camera.zoom.x * pow(1.3, amount if event.button_index == MOUSE_BUTTON_WHEEL_UP else -amount), anchor)
			MOUSE_BUTTON_LEFT:
				select_at(anchor)
				if dock.current=="":
					dock.open("cell")
				elif _inspector.is_visible_in_tree():
					dock.arrange.call_deferred()
			_:
				return
	else:
		return
	get_viewport().set_input_as_handled()


func _update_diagnostics() -> void:
	var metres := _camera.position * float(_info.metres_per_cell)
	var now := Time.get_ticks_usec()
	var elapsed := (now - _measurement_usec) / 1e6
	if elapsed >= 0.5:
		var clock := _world.lab_clock()
		var tick := int(clock.get("tick", 0))
		var running: bool = clock.get("state") == "running"
		_measured_fps = _measurement_frames / elapsed
		_measured_ticks = maxf(0, tick - _measurement_tick) / elapsed if _measurement_running and running else 0.0
		_measurement_running = running
		_measurement_usec = now
		_measurement_tick = tick
		_measurement_frames = 0
	_reported_chunks = _terrain.rendered_tiles()
	_reported_lod = _terrain.detail_level()
	var detail := "Visão geral"
	if _reported_lod == 1:
		detail = "%d / %d chunks detalhados" % [_reported_chunks, _info.total_chunks]
	elif _reported_lod > 1:
		detail = "%d mosaicos intermediários" % _reported_chunks
	var performance := "%.1f FPS · %.2f ms/frame · %.1f ticks/s" % [
		_measured_fps, 1000.0 / _measured_fps, _measured_ticks] if _measured_fps > 0.0 else "Medindo desempenho…"
	_diagnostics.text = "%s\n%s · Centro %.1f m, %.1f m" % [performance, detail, metres.x, metres.y]


func _change_mode(index: int) -> void:
	_selector.select(index)
	_terrain.set_mode(index)
	_update_legend()
	_update_thermal_cell()


func _update_legend() -> void:
	_legend.text = LEGENDS[_selector.selected]
	if _selector.selected == 0 and not _terrain.vegetation:
		_legend.text = "Azul · água   |   Tons minerais · superfície"


func _show_detail(open: bool, page: int) -> void:
	if open:
		dock.panel.hide()
		dock.mark("stats")
		_show_lab(false)
		if page==DetailPage.GEOGRAPHY: _update_statistics()
		if page==DetailPage.TOTALS: _update_matter_statistics()
	_detail_page = page
	%StatsButton.set_pressed_no_signal(open and page != DetailPage.CELL)
	%MatterButton.set_pressed_no_signal(open and page == DetailPage.CELL)
	for index in _detail_tabs.size():
		_detail_tabs[index].set_pressed_no_signal(page == index)
	_stats_body.visible = page == DetailPage.GEOGRAPHY
	_matter_stats_body.visible = page == DetailPage.TOTALS
	_matter_cell_body.visible = page == DetailPage.CELL
	_thermal_stats.visible = page == DetailPage.THERMAL
	if open and page == DetailPage.THERMAL:
		_update_thermal_statistics()
	_update_matter_cell()
	_stats_panel.visible = open
	if open: dock.arrange()
	_scroll.set_deferred("scroll_vertical", 0)


func _update_sun() -> void:
	if _info.is_empty():
		return
	var sky := _world.solar_info()
	_terrain.lighting(sky, %Night.button_pressed)
	if not %Solar.is_visible_in_tree() and not dock.current=="world": return
	%Solar.text = ("%s   ·   Dia %d   ·   Ano %d   ·   %s\nSol %+.1f°   ·   %.1f W/m²  no plano horizontal\nAbsorvida %.3f MJ   ·   Emitida %.3f MJ") % [
		SolarLab.time_text(sky.local_s), sky.ordinal, sky.year, SolarLab.SEASONS[sky.season],
		sky.height, sky.irradiance, sky.absorbed_j / 1e6, sky.emitted_j / 1e6]


func _update_thermal_cell() -> void:
	if not _inspector.visible: return
	if _clicked_cell.x < 0:
		_thermal_cell.hide()
		%CellScroll.hide()
		return
	var cell := _world.thermal_cell(_clicked_cell)
	_thermal_cell.visible = not cell.is_empty()
	%CellScroll.visible = _thermal_cell.visible
	if not _thermal_cell.visible:
		return
	var text := "Temperatura estimada %.2f K · %s" % [cell.estimated, "região ativa" if cell.active else "região inativa"]
	if _selector.selected>=58:
		var s:=_world.soil_info(_clicked_cell)
		var quality: String=["indeterminado","calculado","estimado","fora do domínio"][s.quality]
		var status: String="%.3f · %s" % [s.ph,quality] if s.ph>=0 else quality
		text="Bacia %d · %.0f m² · %.1f h\n" % [s.id,s.area,s.elapsed/3600.]
		if _selector.selected>=63 and _selector.selected<=72:
			var j:=_selector.selected-63
			var label: String=["C","H","O","N","P","S","K","Ca","Mg","Fe"][j]
			var origin: String=["CO₂ e carbonatos","Água e minerais hidratados","Água, óxidos e sais","Nitrato · N₂ não utilizável","Apatita e fosfatos","Anidrita e sulfatos","Feldspato e sais","Calcita, apatita e silicatos","Diopsídio e sulfato","Goethita e sulfato"][j]
			var a: Array=s.elements[j]
			text+="%s   ·   %s\n" % [label,origin]
			text+="Potencial %.6f µmol/m²\n" % (a[3]*1e6/s.area)
			text+="Coluna inicial · %.3f mol conhecidos\n" % a[10]
			text+="Bacia · mol de %s\n" % label
			text+="Matriz ativa %.3f · reativo %.5f\n" % [a[0],a[1]]
			text+="Poros %.6f · adsorvido %.6f\n" % [a[2],a[5]]
			text+="Superfície %.5f · subsolo %.5f\n" % [a[8],a[7]]
			text+="Sedimentos %.5f · água do solo %.2f\n" % [a[6],a[4]]
			text+="Ar regional %.3f mol\n" % a[9]
			if j==3: text+="N₂ nos poros %.4f mol\n" % s.n2
		elif _selector.selected in [62,73,74]:
			text+="pH %s\n" % status
			if s.ph>=0:
				text+="Alcalinidade %.3f µeq/kg\nTampão %.3f µmol/(kg·pH)\n" % [s.alk*1e6,s.buffer*1e6]
				text+="C inorgânico %.3f µmol/kg\nHCO₃⁻ %.3f · CO₃²⁻ %.4f µmol/kg\n" % [s.dic*1e6,s.hco3*1e6,s.co3*1e6]
			text+="Histórico %.0f h · amplitude %.3f pH" % [s.history/3600.,s.swing]
		else:
			text+="Subsolo %.3f kg/m²\n" % (s.deep/s.area)
			text+="Saturação profunda %.4f%%\n" % (100*s.deep/s.capacity) if s.capacity>0 else "Sem camada profunda\n"
			text+="Infiltração %.4f kg/m²\n" % (s.infiltrated/s.area)
			text+="Acessórios alterados %.4f mg/m²\n" % (s.weathered*1e6/s.area)
			text+="Transições de gelo %.0f\n" % s.cycles
			text+="Erosão %.3f kg · depósito %.3f kg\n" % [s.removed,s.deposited]
			text+="pH %s" % status
	elif _selector.selected>=56:
		var e := _world.habitat_info(_clicked_cell,_selector.selected==57)
		var result: String=["Compatível","Incompatível","Dados insuficientes"][e.status]
		var days: String="sem histórico" if e.seconds==0 else "%.2f dias · amplitude %.1f K" % [e.seconds/86400,e.swing]
		text="Bacia %d   ·   %s\n" % [e.basin,result]
		if e.failed: text+="Limitantes · "+", ".join(e.failed)+"\n"
		if e.unknown: text+="Indeterminados · "+", ".join(e.unknown)+"\n"
		text+=("Líquido %.3f kg/m² · %.1f K · UR %.1f%%\nPressão %.1f Pa · O₂ %.0f · N₂ %.0f Pa\nCO₂ %.2f · vapor %.2f Pa\nSol %.1f W/m² · %s\npH %s · sais %s\nHistórico · %s\n") % [
			e.water,e.kelvin,e.humidity*100,e.pa,e.gas[1],e.gas[0],e.gas[3],e.gas[4],e.sun,
			"estimativa" if e.seconds==0 else "saldo %+.1f W/m²" % e.net,
			"%.2f" % e.ph if e.ph>=0 else "indeterminado",
			"%.5f mol/kg" % e.salt if e.salt>=0 else "sem solução",days]
		if _selector.selected==57: text+="Histórico químico %.0f h · ΔpH %.2f\n" % [e.chem_seconds/3600.,e.chem_swing]
		text+="Disponíveis nos poros (µmol/m²)\n"
		for j in 10:
			text+="%s %.4f  " % [["C","H","O","N","P","S","K","Ca","Mg","Fe"][j],e.available[j]*1e6]
			if j in [4,9]: text+="\n"
	elif _selector.selected in [0,55]:
		var b := _world.biome_info(_clicked_cell)
		var basis := "Clima consolidado" if b.consolidated else "Estimativa climática"
		text = ("%s · potencial\n%s · %.1f dias observados\n%.1f °C · %.0f mm/ano · UR %.1f%%\nCobertura %.1f%% · copas %.1f%%\n") % [
			b.name,basis,b.elapsed/86400,b.celsius,b.annual_mm,100*b.humidity,100*b.cover,100*b.canopy] + text
	elif _selector.selected >= 47:
		var s := _world.soil_info(_clicked_cell)
		var quality: String=["indeterminado","calculado","estimado","fora do domínio"][s.quality]
		var ph := "%.2f · %s" % [s.ph,quality] if s.ph>=0 else quality
		text = ("Solo da bacia · %s · pH %s\nAreia %.1f%% · silte %.1f%% · argila %.1f%%\nCascalho %.1f%% · poros %.1f%% · água %.2f%%\nSaturação %.2f%% · retenção %.1f%%\nPotencial %.4f · salinidade %.5f mol/kg\nRetirados %.3f kg · depósito %.3f kg\nCota com sedimentos %.5f m\n") % [
			["areia","silte","argila","cascalho"][s.type],ph,s.texture[0]*100,s.texture[1]*100,s.texture[2]*100,
			s.texture[3]*100,s.porosity*100,s.moisture*100,s.saturation*100,s.retention*100,s.fertility,s.salinity,
			s.removed,s.deposited,s.modified] + text
	elif _selector.selected >= 40:
		var c := _world.climate_info(_clicked_cell)
		var hist := "Estimativa inicial %.2f K · sem histórico" % c.initial
		if c.seconds > 0:
			hist = ("%s · %.1f h\nMédia %.2f K · mín %.2f · máx %.2f K\nUR %.1f%% · geada %.1f%% · água %.1f%%\nChuva %.3f mm · evaporação %.3f mm") % [
				"Consolidado" if c.mature else "Observação parcial",c.seconds/3600,c.mean,c.min,c.max,
				c.rh_mean*100,c.frost*100,c.water_mean*100,c.rain_mm,c.evap_mm]
		hist+="\nAridez · "+("%.3f" % c.aridity if c.aridity>=0 else ("sem fluxo" if c.observed else "sem observações"))
		text = ("Tempo · ar %.2f K · superfície %.2f K\n%.1f Pa · UR %.1f%% · nuvens %.1f%%\nSol %.1f · saldo %+.1f W/m² · água %.1f%%\nFluxo L/S %.1f, %.1f kg/s\nChuva %.4f · evap. %.4f mm/h\n") % [
			c.air,c.ground,c.pa,c.rh*100,c.cloud*100,c.solar,c.net,c.supply*100,c.east,c.south,c.rain,c.evap] + hist + "\n" + text
		if not c.observed:
			text=("Ar %.2f K · %.1f Pa · UR %.1f%%\nFluxos ainda sem amostras\n" % [c.air,c.pa,c.rh*100])+hist
	elif _selector.selected >= 31:
		var h := _world.water_info(_clicked_cell,false)
		text = "Bacia #%d · fundo local %.2f m\nProfundidade local %.3f m · nível %.3f m\n%.1f m² inundados · %.2f m³ · %.2f kg de gelo\nFluxo (L, S) %.2f, %.2f kg/s · solo %.2f%%\n" % [
			h.id,h.terrain,h.local_depth,h.level,h.area,h.volume,h.ice,h.east,h.south,h.saturation*100] + text
		text="Atividade hídrica · %s\n" % ["Adormecida","Estável","Ativa","Crítica"][h.activity]+text
	elif _selector.selected >= 24:
		var air := _world.air_info(_clicked_cell, false)
		text = "Ar regional simulado · %.2f K · %.1f Pa\n%.4f kg/m³ · UR %.2f%% · CO₂ %.1f ppm\nO₂ %.3f%% · transporte (L, S) %.2f, %.2f kg/s\n" % [
			air.kelvin, air.pressure, air.density, air.relative*100, air.gases[3][1]*1e6,
			air.gases[1][1]*100, air.east, air.south] + text
	if _selector.selected>=56:
		_thermal_cell.text=text.strip_edges()
		return
	var light := _world.solar_cell(_clicked_cell)
	text += "\n%s · %.1f m² · α %.2f · ε %.2f\nIncidente %.1f · absorvida %.1f W/m²" % [
		light.material, light.area, light.albedo, light.emissivity, light.flux, light.absorbed]
	if light.active:
		text += "\nEmissão %.2f W/m² · superfície %.4f K" % [light.emission, light.kelvin]
	else:
		text += "\nSem detalhe térmico local. Ative pelo laboratório solar."
	for layer: Dictionary in cell.layers:
		text += "\n%s (%.2f m) · %s\nAtual %.3f K · inicial %.3f K\n%.0f kg · %.2f MJ" % [
			layer.layer, layer.depth, layer.material, layer.kelvin, layer.initial_k, layer.mass,
			layer.stored / 1e6]
		if layer.capacity == null:
			text += " · transição de fase"
		else:
			text += " · C %.2f MJ/K\nc %.1f J/(kg·K)" % [layer.capacity / 1e6, layer.cp]
		text += " · k %.3f W/(m·K)" % layer.conductivity
	_thermal_cell.text = text


func _update_thermal_statistics() -> void:
	var regions := _world.thermal_statistics()
	if regions.is_empty():
		return
	var lab := _world.thermal_report(0, 0)
	var temperature := "%.2f a %.2f K" % [regions.min_k, regions.max_k] if regions.regions > 0 else "—"
	_thermal_stats.text = (
		"Terreno térmico ativo\n%d %s · %d reservatórios\nTemperatura %s\n"
		+ "Massa térmica %.3f × 10⁹ kg\nEnergia sensível %.3f TJ\nCondução acumulada %.3f J\nResíduos %s kg / %s J\n"
		+ "Balanço solar · regiões ativas\nIncidente %.3f MJ · refletida %.3f MJ\nAbsorvida %.3f MJ · emitida %.3f MJ\nEstoque térmico %.4f TJ · resíduo da partição %s J\n"
		+ "Último passo térmico %.3f ms\n\n"
		+ "Reservatórios do laboratório\n%d reservatórios · %.4f kg\n"
		+ "Sólido %.4f · líquido %.4f · gás %.4f kg\nEnergia sensível %s J · entalpia %s J\n"
		+ "Resíduos %s kg / %s J\n\n"
		+ "Mecânica experimental\nCinética %s J · potencial %s J\n"
		+ "Energia de corpos introduzidos %s J\nEnergia de corpos removidos %s J\n"
		+ "Trabalho externo %s J\nDissipação pendente %s J\nResíduo mecânico %s J"
	) % [regions.regions, "região" if regions.regions == 1 else "regiões", regions.reservoirs, temperature,
		regions.mass / 1e9, regions.sensible / 1e12, regions.conducted, String.num_scientific(regions.mass_residual),
		String.num_scientific(regions.energy_residual), regions.incident_j / 1e6, regions.reflected_j / 1e6,
		regions.absorbed_j / 1e6, regions.emitted_j / 1e6, regions.stored_j / 1e12, String.num_scientific(regions.partition_error), regions.ms, lab.totals.reservoirs, lab.totals.mass,
		lab.totals.solid, lab.totals.liquid, lab.totals.gas, String.num_scientific(lab.totals.sensible),
		String.num_scientific(lab.totals.enthalpy), String.num_scientific(lab.matter.residual),
		String.num_scientific(lab.energy.residual), String.num_scientific(regions.kinetic),
		String.num_scientific(regions.potential), String.num_scientific(regions.mechanical_in),
		String.num_scientific(regions.mechanical_out), String.num_scientific(regions.work),
		String.num_scientific(regions.dissipation), String.num_scientific(regions.mechanical_residual)]


func _show_lab(open: bool) -> void:
	if open:
		bio.hide()
		cells.hide()
		dock.panel.hide()
		dock.mark("lab")
		_show_detail(false, _detail_page)
		dock.arrange()
	%LabButton.set_pressed_no_signal(open)
	_lab.visible = open
	$ExperimentView.visible = open
	RenderingServer.viewport_set_measure_render_time(get_viewport().get_viewport_rid(), open)


func _update_statistics() -> void:
	var stats := _world.world_statistics()
	var text := (
		"Terra %.2f%% · água %.2f%%\n"
		+ "Altitude mín., média e máx.\n%.1f / %.1f / %.1f m\n"
		+ "Maior profundidade %.1f m\n\n"
		+ "Regiões terrestres  %d\nOceanos  %d · lagos  %d\nRedes fluviais conectadas  %d\n\n"
		+ "Inclinações <3° / <12° / <28° / ≥28°\n"
	) % [stats.land_percent, 100.0 - stats.land_percent, stats.minimum, stats.mean, stats.maximum,
		stats.maximum_depth, stats.land_regions, stats.oceans, stats.lakes, stats.river_regions]
	var slopes: Array = stats.slope_cells
	var cell_count := float(_info.size_cells.x * _info.size_cells.y)
	text += "%.1f%% / %.1f%% / %.1f%% / %.1f%%\n\nÁrea por material superficial\n" % [
		slopes[0] * 100.0 / cell_count, slopes[1] * 100.0 / cell_count,
		slopes[2] * 100.0 / cell_count, slopes[3] * 100.0 / cell_count]
	for name: String in stats.surface_km2:
		text += "%s · %.2f km²\n" % [name, stats.surface_km2[name]]
	_stats_body.text = text.strip_edges()


func _update_matter_statistics() -> void:
	var data := _world.world_matter_statistics()
	if data.is_empty():
		return
	var text := (
		"Inventário do mundo\n%.2f m abaixo da superfície local\n\n"
		+ "Volume das camadas   %.4f km³\nPartículas   %.4f km³\nPoros   %.4f km³\n"
		+ "Massa seca   %.2f Mt\n\n"
		+ "Água inicial   %.4f km³\nMassa inicial da água   %.2f Mt\n"
		+ "Massa total contabilizada   %.2f Mt\n\n"
		+ "Cobertura · mín. / média / máx.\n%.2f / %.2f / %.2f m\n\n"
		+ "Material · volume / massa\n"
	) % [
		data.accounted_depth_m, data.solid_bulk_km3, data.particle_km3, data.pore_km3, data.dry_mass_mt,
		data.water_km3, data.water_mass_mt, data.total_mass_mt, data.minimum_cover_m,
		data.mean_cover_m, data.maximum_cover_m
	]
	for entry: Dictionary in data.materials:
		text += "%s · %.3f km³ / %.2f Mt\n" % [entry.material, entry.volume_km3, entry.mass_mt]
	_matter_stats_body.text = text.strip_edges()


func _update_matter_cell() -> void:
	if _detail_page != DetailPage.CELL:
		%ColumnView.set_column({})
		return
	var data := _world.inspect_matter(_clicked_cell)
	if data.is_empty():
		%ColumnView.set_column({})
		_matter_cell_body.text = "Clique no terreno para ver a coluna física da célula."
		return
	var text := (
		"Célula (%d, %d) · %.2f m²\nColuna contabilizada · %.2f m\n"
		+ "Espessuras, massa seca e composição de referência\n"
	) % [_clicked_cell.x, _clicked_cell.y, data.cell_area_m2, data.accounted_depth_m]
	var titles := ["Cobertura", "Substrato"]
	for i in data.layers.size():
		var layer: Dictionary = data.layers[i]
		if i == 0 and layer.thickness_m <= 0.0:
			text += "Cobertura · 0,00 m · substrato exposto\n\n"
			continue
		text += (
			"%s · %s · %.2f m\n"
			+ "Densidade seca ≈ %.0f kg/m³\nPartículas ≈ %.0f kg/m³ · porosidade ≈ %.1f%%\n"
			+ "%.2f m³ de partículas · %.2f m³ de poros\nMassa seca %.2f t\n"
		) % [titles[i] if i<2 else "Estrato %d"%i, layer.material, layer.thickness_m, layer.dry_bulk_density,
			layer.particle_density, layer.porosity * 100.0, layer.particle_m3, layer.pore_m3, layer.dry_mass_t]
		var composition: Dictionary = _world.material_properties(layer.id).chemistry
		var fractions := PackedStringArray()
		var largest:=0.0
		layer.dominant="Não identificada"
		for entry: Dictionary in composition.fractions:
			if entry.fraction>largest:
				largest=entry.fraction
				layer.dominant="%s  ·  %.0f%%"%[entry.formula,100*entry.fraction]
			fractions.append("%s %.0f%%" % [entry.formula, 100 * entry.fraction])
		if composition.unknown > 0.0:
			fractions.append("fração desconhecida %.0f%%" % (100 * composition.unknown))
		layer.composition=" · ".join(fractions)
		if composition.unknown>largest: layer.dominant="Fração desconhecida  ·  %.0f%%"%(100*composition.unknown)
		text += "Composição de referência · " + layer.composition + "\n\n"
	%ColumnView.set_column(data,_world)
	var solids: Dictionary = data.solids
	var water: Dictionary = data.water
	text += ("Total das camadas · %.2f m³\nPartículas %.2f m³ · poros %.2f m³\nMassa seca %.2f t\n\n"
		+ "Água inicial (H₂O) · %.2f m³ · %.2f t\n") % [
		solids.bulk_m3, solids.particle_m3, solids.pore_m3, solids.dry_mass_t, water.volume_m3, water.mass_t
	]
	if data.has("water_surface_m"):
		text += "Superfície inicial · %.2f m\n" % data.water_surface_m
	text += "Massa total contabilizada · %.2f t" % data.total_mass_t
	_matter_cell_body.text = text


func _fit_zoom() -> float:
	var viewport := get_viewport_rect().size
	return maxf(0.000001, minf(viewport.x / _dimensions.x, viewport.y / _dimensions.y))


func _clamp_camera() -> void:
	var half_view := get_viewport_rect().size * 0.5 / _camera.zoom
	var inset := half_view.min(_dimensions * 0.5)
	_camera.position = _camera.position.clamp(inset, _dimensions - inset)
	_camera.force_update_scroll()


func _on_viewport_resized() -> void:
	if not _info.is_empty():
		zoom_at(_camera.zoom.x, _camera.position)


func _submit_seed(_text: String) -> void:
	_generate_from_field()


func _generate_from_field() -> void:
	if regenerate(_seed_input.text):
		_seed_input.release_focus()
