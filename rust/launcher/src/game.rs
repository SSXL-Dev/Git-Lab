// Starts the engines. This replaces the old start scripts of Linux and Windows.
use crate::config;
use std::{env, fs, path::{Path, PathBuf}, process::{Child, Command}};

/// Engine name prefix and the file the game needs, for "sp", "mp" and "coop".
pub fn info(key: &str) -> Option<(&'static str, &'static str)> {
    match key {
        "sp" => Some(("iowolfsp", "pak0.pk3")),
        "mp" => Some(("iowolfmp", "mp_pak0.pk3")),
        "coop" => Some(("rtcwcoop", "pak0.pk3")),
        _ => None,
    }
}

// file names are matched without case: retail copies use "Pak0.pk3" or "pak0.pk3"
pub fn has_file(root: &Path, name: &str) -> bool {
    fs::read_dir(root.join("main")).map(|d| d.flatten()
        .any(|e| e.file_name().to_string_lossy().eq_ignore_ascii_case(name))).unwrap_or(false)
}

/// The engines lie in the game folder itself, next to main and coopmain, as in the original game.
fn engine(root: &Path, prefix: &str) -> Option<PathBuf> {
    fs::read_dir(root).ok()?.flatten().map(|e| e.path()).find(|p| {
        // Windows builds name them ioWolfSP, ioWolfMP and RTCWCoop, Linux builds use lower case
        let name = p.file_name().unwrap_or_default().to_string_lossy().to_ascii_lowercase();
        p.is_file() && name.starts_with(prefix) && (!cfg!(windows) || name.ends_with(".exe"))
    })
}

/// False when the game folder lost its game libraries (the folder was replaced by another copy).
fn has_libs(root: &Path, key: &str) -> bool {
    let folder = root.join(config::game_folder(key));
    fs::read_dir(folder).map(|d| d.flatten().any(|e| {
        let name = e.file_name().to_string_lossy().to_ascii_lowercase();
        name.starts_with("cgame") && name.contains(key)
    })).unwrap_or(false)
}

pub fn command_file() -> PathBuf { config::dir().join(".cmd") }
pub fn request_file() -> PathBuf { config::dir().join(".request") }
pub fn state_file() -> PathBuf { config::dir().join(".state") }
fn switch_file() -> PathBuf { config::dir().join(".switch") }

/// The other game, when the menu of the game that just ended asked for it.
pub fn take_switch() -> Option<String> {
    let text = fs::read_to_string(switch_file()).ok()?;
    let _ = fs::remove_file(switch_file());
    Some(text.trim().to_string()).filter(|k| info(k).is_some())
}

/// Runs a console command in the running game.
pub fn command(line: &str) -> std::io::Result<()> {
    let tmp = config::dir().join(".cmd.tmp");
    fs::write(&tmp, format!("{line}\n"))?;
    fs::rename(tmp, command_file())
}

/// The full engine arguments. `extra` comes last, so it can override anything.
pub fn arguments(root: &Path, home: &Path, key: &str, extra: &[String]) -> Vec<String> {
    let mut a: Vec<String> = ["+set", "fs_basepath"].map(String::from).into();
    a.push(root.display().to_string());
    // saves and engine settings go to Documents/WolfCore-Engine/<game>/config
    a.extend(["+set", "fs_homepath"].map(String::from));
    a.push(home.display().to_string());
    // the game libraries are loaded from the folder, not from a signed pk3 (as in the Android app)
    if key != "sp" { a.extend(["+set", "sv_pure", "0"].map(String::from)); }
    a.extend_from_slice(extra);
    a
}

#[cfg(target_os = "linux")]
fn library_path(root: &Path) -> String {
    // SDL2 and OpenAL in lib/ are fallbacks, used only when the system has none
    let system = Command::new("ldconfig").arg("-p").output()
        .map(|o| String::from_utf8_lossy(&o.stdout).into_owned()).unwrap_or_default();
    let mut dirs = vec![root.to_path_buf()];
    if !system.contains("libSDL2-2.0.so.0") { dirs.insert(0, root.join("lib/sdl2")); }
    if !system.contains("libopenal.so.1") { dirs.insert(0, root.join("lib/openal")); }
    let mut path = dirs.iter().map(|d| d.display().to_string()).collect::<Vec<_>>().join(":");
    if let Ok(old) = env::var("LD_LIBRARY_PATH") { path = format!("{path}:{old}"); }
    path
}

fn copy_tree(from: &Path, to: &Path) -> std::io::Result<()> {
    fs::create_dir_all(to)?;
    for entry in fs::read_dir(from)?.flatten() {
        let target = to.join(entry.file_name());
        if entry.path().is_dir() { copy_tree(&entry.path(), &target)?; } else { fs::copy(entry.path(), target)?; }
    }
    Ok(())
}

/// The engine's home of one game. Saves of earlier versions (one shared config folder) are copied over once.
fn home_dir(key: &str) -> Result<PathBuf, String> {
    let home = config::game_dir(key).join("config");
    if !home.is_dir() {
        let old = config::dir().join(config::game_folder(key));
        let done = if old.is_dir() { copy_tree(&old, &home.join(config::game_folder(key))) } else { Ok(()) };
        done.and_then(|()| fs::create_dir_all(&home)).map_err(|e| format!("Cannot create {}: {e}", home.display()))?;
    }
    Ok(home)
}

pub fn start(root: &Path, key: &str, extra: &[String]) -> Result<Child, String> {
    let (prefix, need) = info(key).ok_or_else(|| format!("Unknown game: {key}"))?;
    if !has_file(root, need) {
        return Err(format!("{need} is missing. Copy your RTCW files into {}", root.join("main").display()));
    }
    let exe = engine(root, prefix).ok_or_else(|| format!("The engine {prefix} is missing from the game folder."))?;
    let home = home_dir(key)?;
    fs::create_dir_all(config::dir()).map_err(|e| format!("Cannot create {}: {e}", config::dir().display()))?;
    if !has_libs(root, key) {
        return Err("Game libraries are missing. Extract the zip again, then copy only your .pk3 files into main.".into());
    }
    for f in [command_file(), request_file(), state_file(), switch_file()] { let _ = fs::remove_file(f); }
    let mut cmd = Command::new(&exe);
    cmd.args(arguments(root, &home, key, extra)).current_dir(root);
    // the in-game servers menu and the launcher talk through these files
    cmd.env("WC_CMDFILE", command_file()).env("WC_REQFILE", request_file())
       .env("WC_STATEFILE", state_file()).env("WC_SWITCHFILE", switch_file());
    #[cfg(target_os = "linux")]
    cmd.env("LD_LIBRARY_PATH", library_path(root));
    #[cfg(unix)]
    {
        // some unzip tools drop the executable bit
        use std::os::unix::fs::PermissionsExt;
        let _ = fs::set_permissions(&exe, fs::Permissions::from_mode(0o755));
    }
    if let Ok(log) = fs::File::create(config::log_file(key)) {
        if let Ok(err) = log.try_clone() { cmd.stdout(log).stderr(err); }
    }
    cmd.spawn().map_err(|e| format!("Could not start the game: {e}"))
}

/// The game folder: where the program is.
pub fn root_dir() -> PathBuf {
    env::var_os("WOLFCORE_DIR").map(PathBuf::from)
        .or_else(|| env::current_exe().ok()?.parent().map(Path::to_path_buf))
        .unwrap_or_else(|| PathBuf::from("."))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn multiplayer_is_not_pure_and_extra_comes_last() {
        let a = arguments(Path::new("/g"), Path::new("/d"), "mp", &["+connect".into(), "1.2.3.4".into()]).join(" ");
        assert!(a.starts_with("+set fs_basepath /g +set fs_homepath /d +set sv_pure 0"), "{a}");
        assert!(a.ends_with("+connect 1.2.3.4"), "{a}");
        assert!(!arguments(Path::new("/g"), Path::new("/d"), "sp", &[]).contains(&"sv_pure".to_string()));
    }

    #[test]
    fn engines_are_found_whatever_the_case_of_their_name() {
        let root = env::temp_dir().join(format!("wc-engine-{}", std::process::id()));
        fs::create_dir_all(&root).unwrap();
        for name in ["ioWolfSP.x86_64.exe", "ioWolfMP.x86_64.exe", "RTCWCoop.x86_64.exe"] {
            fs::write(root.join(name), "").unwrap();
        }
        for key in ["sp", "mp", "coop"] { assert!(engine(&root, info(key).unwrap().0).is_some(), "{key}"); }
        fs::remove_dir_all(root).unwrap();
    }
}
