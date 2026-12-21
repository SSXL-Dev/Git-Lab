// Games page. It starts the engines through the same start script as the current launchers.
use slint::{Color, Image, ModelRc, VecModel};
use std::{env, fs, path::{Path, PathBuf}, process::{Child, Command}, rc::Rc, cell::RefCell};

slint::include_modules!();

// key, name, subtitle, required file, colour, card picture
const GAMES: [(&str, &str, &str, &str, u32, &[u8]); 3] = [
    ("sp", "Single Player", "RTCW campaign", "pak0.pk3", 0x4ADE80, include_bytes!("../ui/art/card_sp.png")),
    ("mp", "Multiplayer", "RTCW online", "mp_pak0.pk3", 0xF87171, include_bytes!("../ui/art/card_mp.png")),
    ("coop", "Co-op", "RTCW Coop · coopmain", "pak0.pk3", 0x60A5FA, include_bytes!("../ui/art/card_coop.png")),
];

fn root_dir() -> PathBuf {
    env::var_os("WOLFCORE_DIR").map(PathBuf::from)
        .or_else(|| env::current_exe().ok()?.parent().map(Path::to_path_buf))
        .unwrap_or_else(|| PathBuf::from("."))
}

// file names are matched without case: retail copies use "Pak0.pk3" or "pak0.pk3"
fn has_file(root: &Path, name: &str) -> bool {
    fs::read_dir(root.join("main")).map(|d| d.flatten()
        .any(|e| e.file_name().to_string_lossy().eq_ignore_ascii_case(name))).unwrap_or(false)
}

fn starter(root: &Path) -> Command {
    if cfg!(windows) {
        let mut c = Command::new("cmd");
        c.arg("/C").arg(root.join("bin").join("wolfcore.bat"));
        c
    } else {
        Command::new(root.join("WolfCore-Engine"))
    }
}

fn png(bytes: &[u8]) -> Image {
    let img = image::load_from_memory(bytes).expect("embedded picture").into_rgba8();
    let buf = slint::SharedPixelBuffer::clone_from_slice(img.as_raw(), img.width(), img.height());
    Image::from_rgba8(buf)
}

fn main() -> Result<(), slint::PlatformError> {
    let root = root_dir();
    let app = App::new()?;
    let games: Vec<Game> = GAMES.iter().map(|&(key, name, sub, need, rgb, art)| Game {
        key: key.into(), name: name.into(), sub: sub.into(), need: need.to_uppercase().into(),
        ready: has_file(&root, need),
        color: Color::from_argb_encoded(0xFF00_0000 | rgb),
        art: png(art),
    }).collect();
    app.set_games(ModelRc::new(VecModel::from(games)));
    app.set_data_folder(root.join("main").display().to_string().into());
    app.set_data_ready(has_file(&root, "pak0.pk3") || has_file(&root, "mp_pak0.pk3"));

    let child: Rc<RefCell<Option<Child>>> = Rc::default();
    let weak = app.as_weak();
    app.on_play(move |key| {
        let Some(app) = weak.upgrade() else { return };
        let mut child = child.borrow_mut();
        if child.as_mut().is_some_and(|c| matches!(c.try_wait(), Ok(None))) {
            app.set_status("A game is already running.".into());
            return;
        }
        let need = GAMES.iter().find(|g| g.0 == key.as_str()).map(|g| g.3).unwrap_or("pak0.pk3");
        if !has_file(&root, need) {
            app.set_status(format!("{need} is missing. Copy your RTCW files into the game data folder.").into());
            return;
        }
        match starter(&root).arg(key.as_str()).current_dir(&root).spawn() {
            Ok(c) => { *child = Some(c); app.set_status("Game started.".into()); }
            Err(e) => app.set_status(format!("Could not start the game: {e}").into()),
        }
    });
    app.run()
}
