extends SceneTree
func _initialize():
    print(Engine.get_license_text())
    for item in Engine.get_copyright_info():
        print(item.name)
        for part in item.parts:
            for line in part.copyright:
                print("  ", line)
            print("  ", part.license)
    var licenses := Engine.get_license_info()
    for key in licenses:
        print(key, "\n", licenses[key])
    quit()
