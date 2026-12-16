extends SceneTree

func _initialize() -> void:
	var path:=OS.get_cmdline_user_args()[0]
	var output:=FileAccess.open(path,FileAccess.WRITE)
	if not output:
		quit(1)
		return
	output.store_line("Godot Engine 4.8  |  https://godotengine.org")
	output.store_line(Engine.get_license_text())
	for component in Engine.get_copyright_info():
		output.store_line("\n"+component.name)
		for part in component.parts:
			output.store_line("Files: "+", ".join(part.files))
			output.store_line("\n".join(part.copyright))
			output.store_line("License: "+part.license)
	var licenses:=Engine.get_license_info()
	for id in licenses:
		output.store_line("\n"+id+"\n"+licenses[id])
	output.close()
	quit()
