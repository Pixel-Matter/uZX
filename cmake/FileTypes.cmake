# The file types each app registers with the system, one a line:
#   id | name | MIME type (Linux) | role | rank | extensions
# Role and rank are macOS's (CFBundleTypeRole, LSHandlerRank). The rank tells Finder how strong the claim is: the
# Player is the default app for tunes, and an alternate one for .uzx (Studio's), which it opens only when no app
# claims them more strongly.
# The extensions are uZX::getTuneExtensions() without early Vortex Tracker's .txt, so that the Player isn't offered
# for every text file; a test in src/util/Helpers.test.cpp compares the two.
set(UZX_PROJECT_TYPE "μZX Project|application/x-uzx|Editor")
set(uZXPlayer_FILE_TYPES
    "psg|PSG File|audio/x-psg|Viewer|Default|psg"
    "taym|TAYM File|audio/x-taym|Viewer|Default|taym"
    "mtc|Multitrack Container|audio/x-mtc|Viewer|Default|mtc mct"
    "module|Tracker Module|audio/x-zx-module|Viewer|Default|pt3 pt2 pt1 stc st1 st3 stp asc as0 sqt psc psm gtr ftc vt2"
    "project|${UZX_PROJECT_TYPE}|Alternate|uzx"
)
set(uZX_FILE_TYPES "project|${UZX_PROJECT_TYPE}|Default|uzx")

# Splits a line of the table into type_id, type_name, type_mime, type_role, type_rank and type_extensions (a list).
macro(_uzx_read_file_type line)
    string(REPLACE "|" ";" _fields "${line}")
    list(GET _fields 0 type_id)
    list(GET _fields 1 type_name)
    list(GET _fields 2 type_mime)
    list(GET _fields 3 type_role)
    list(GET _fields 4 type_rank)
    list(GET _fields 5 type_extensions)
    separate_arguments(type_extensions)
endmacro()

# Info.plist entries for juce_add_gui_app's PLIST_TO_MERGE. Not DOCUMENT_EXTENSIONS: JUCE gives all of those one
# entry ranked Default.
function(uzx_file_types_plist target out)
    set(plist "<plist><dict><key>CFBundleDocumentTypes</key><array>")
    foreach(line IN LISTS ${target}_FILE_TYPES)
        _uzx_read_file_type("${line}")
        string(APPEND plist "\n  <dict><key>CFBundleTypeName</key><string>${type_name}</string>"
                            "\n    <key>CFBundleTypeExtensions</key><array>")
        foreach(ext IN LISTS type_extensions)
            string(APPEND plist "<string>${ext}</string>")
        endforeach()
        string(APPEND plist "</array>\n    <key>CFBundleTypeRole</key><string>${type_role}</string>"
                            "<key>LSHandlerRank</key><string>${type_rank}</string></dict>")
    endforeach()
    set(${out} "${plist}\n</array></dict></plist>" PARENT_SCOPE)
endfunction()

# All of the target's extensions, separated by spaces.
function(uzx_file_extensions target out)
    set(all "")
    foreach(line IN LISTS ${target}_FILE_TYPES)
        _uzx_read_file_type("${line}")
        list(APPEND all ${type_extensions})
    endforeach()
    list(JOIN all " " all)
    set(${out} "${all}" PARENT_SCOPE)
endfunction()

# Writes what CI packs with the app to <build>/package/<target>/:
#   linux/        the menu entry, MIME types and icon, with the install.sh that puts them in place
#   installer.iss the Inno Setup script of the Windows installer
function(uzx_write_packaging target product linux_id categories icon)
    set(dir "${CMAKE_BINARY_DIR}/package/${target}")
    set(mime_types "")
    set(mime_xml "")
    set(registry "")
    foreach(line IN LISTS ${target}_FILE_TYPES)
        _uzx_read_file_type("${line}")
        string(APPEND mime_types "${type_mime};")
        string(APPEND mime_xml "  <mime-type type=\"${type_mime}\">\n    <comment>${type_name}</comment>\n")
        set(prog_id "${target}.${type_id}")
        set(key "Root: HKA; Subkey: \"Software\\Classes\\${prog_id}")
        string(APPEND registry
            "${key}\"; ValueType: string; ValueData: \"${type_name}\"; Flags: uninsdeletekey\n"
            "${key}\\shell\\open\\command\"; ValueType: string; ValueData: \"\"\"{app}\\{#Exe}\"\" \"\"%1\"\"\"\n")
        foreach(ext IN LISTS type_extensions)
            string(APPEND mime_xml "    <glob pattern=\"*.${ext}\"/>\n")
            set(key "Root: HKA; Subkey: \"Software\\Classes\\.${ext}")
            # Uninstalling goes through these backwards, so the list empties before the key it is in
            string(APPEND registry
                "${key}\"; ValueType: string; ValueData: \"${prog_id}\"; Flags: uninsdeletevalue uninsdeletekeyifempty; Check: Unclaimed('.${ext}')\n"
                "${key}\\OpenWithProgids\"; ValueType: string; ValueName: \"${prog_id}\"; Flags: uninsdeletevalue uninsdeletekeyifempty\n")
        endforeach()
        string(APPEND mime_xml "  </mime-type>\n")
    endforeach()

    file(WRITE "${dir}/linux/${linux_id}.desktop" "[Desktop Entry]
Type=Application
Name=${product}
Exec=${linux_id} %F
Icon=${linux_id}
Terminal=false
Categories=${categories}
MimeType=${mime_types}
")
    file(WRITE "${dir}/linux/${linux_id}.xml" "<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<mime-info xmlns=\"http://www.freedesktop.org/standards/shared-mime-info\">
${mime_xml}</mime-info>
")
    configure_file("${CMAKE_SOURCE_DIR}/resources/linux/install.sh" "${dir}/linux/install.sh" COPYONLY)
    configure_file("${icon}" "${dir}/linux/${linux_id}.png" COPYONLY)
    configure_file("${CMAKE_SOURCE_DIR}/resources/windows/installer.iss" "${dir}/installer.iss" @ONLY)
endfunction()
