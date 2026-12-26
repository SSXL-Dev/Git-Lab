// The WolfCore Engine launcher (Linux and Windows): the three games on one screen.
//
//   WolfCore-Engine                  the window
//   WolfCore-Engine sp|mp|coop [..]  starts that game directly, extra engine arguments may follow
//
// The servers menu is drawn by the engine (F10). The launcher stays in the background while a game runs and does
// for that menu what needs the relay server or the saved settings, through two small files.
#![windows_subsystem = "windows"]
// Rust 1.93+ reports the linker's harmless ".drectve ... unrecognized" notes of the Windows cross build
#![cfg_attr(windows, allow(linker_messages))]

mod config;
mod direct;
mod game;
mod online;

use config::Config;
use slint::{Image, ModelRc, VecModel};
use std::{cell::RefCell, env, fs, process::Child, rc::Rc, sync::{Arc, Mutex}};

slint::include_modules!();

const GAMES: [(&str, &[u8]); 3] = [
    ("sp", include_bytes!("../../../linux/art/card_sp.png")),
    ("mp", include_bytes!("../../../linux/art/card_mp.png")),
    ("coop", include_bytes!("../../../linux/art/card_coop.png")),
];

fn png(bytes: &[u8]) -> Image {
    let img = image::load_from_memory(bytes).expect("embedded picture").into_rgba8();
    let buf = slint::SharedPixelBuffer::clone_from_slice(img.as_raw(), img.width(), img.height());
    Image::from_rgba8(buf)
}

/// Only the characters of an address: nothing else may reach the console of the game.
fn clean_address(raw: &str) -> String {
    raw.chars().filter(|c| c.is_ascii_alphanumeric() || ".:_-[]".contains(*c)).collect()
}

/// What the in-game menu shows and only the launcher knows.
#[derive(Default)]
struct Online {
    status: String,
    rooms: Vec<online::Room>,
}

struct Menu {
    conf: Config,
    online: Arc<Mutex<Online>>,
    sharing: Option<online::Host>,
    written: String,
}

impl Menu {
    /// One request line of the in-game menu.
    fn request(&mut self, game: &str, line: &str) {
        let f: Vec<&str> = line.split('\t').collect();
        let arg = |i: usize| f.get(i).copied().unwrap_or_default();
        let relay = self.conf.text("relay", "");
        let online = self.online.clone();
        match arg(0) {
            "open" => online.lock().unwrap().status.clear(),
            "joined" => {
                let address = clean_address(arg(1));
                if !address.is_empty() { self.conf.add_saved(game, &address); }
            }
            "save" | "delete" => {
                let mut list = self.conf.saved(game);
                let Ok(i) = arg(1).parse::<usize>() else { return };
                if i >= list.len() { return; }
                let address = clean_address(arg(3));
                if arg(0) == "delete" { list.remove(i); }
                else if !address.is_empty() { list[i] = (arg(2).trim().into(), address); }
                self.conf.set_saved(game, &list);
            }
            "relay" => {
                self.conf.set("relay", arg(1).trim().into());
                self.conf.save();
            }
            "join-code" => {
                let code = arg(1).to_string();
                online.lock().unwrap().status = "Looking for the game...".into();
                std::thread::spawn(move || {
                    let status = match online::join(&relay, &code) {
                        Ok(Some(address)) => match game::command(&format!("wcjoin {}", clean_address(&address))) {
                            Ok(()) => String::new(),
                            Err(e) => e.to_string(),
                        },
                        Ok(None) => "No game has this code.".into(),
                        Err(e) => e,
                    };
                    online.lock().unwrap().status = status;
                });
            }
            "list" => {
                if relay.is_empty() {
                    online.lock().unwrap().status = "Join by code needs no server. A public list needs a relay.".into();
                    return;
                }
                std::thread::spawn(move || {
                    let found = online::list(&relay);
                    let mut o = online.lock().unwrap();
                    match found {
                        Ok(rooms) => { o.status.clear(); o.rooms = rooms; }
                        Err(e) => o.status = e,
                    }
                });
            }
            "host" => {
                self.sharing = Some(online::Host::start(relay, arg(2).into(), arg(1) == "1"));
            }
            "stop" => self.sharing = None,
            _ => {}
        }
    }

    fn state(&self, game: &str) -> String {
        let clean = |s: &str| s.replace(['\t', '\n', '\r'], " ");
        let o = self.online.lock().unwrap();
        let (code, error) = self.sharing.as_ref().map(|h| h.state()).unwrap_or_default();
        let status = if error.is_empty() { &o.status } else { &error };
        let mut s = format!("relay\t{}\nstatus\t{}\nhosting\t{}\ncode\t{}\n",
            clean(&self.conf.text("relay", "")), clean(status), self.sharing.is_some() as u8, clean(&code));
        for (name, address) in self.conf.saved(game) { s += &format!("saved\t{}\t{}\n", clean(&name), clean(&address)); }
        for r in &o.rooms { s += &format!("room\t{}\t{}\t{}\n", clean(&r.name), r.players, clean(&r.address)); }
        s
    }

    /// Reads what the menu asked for and tells it what changed.
    fn serve(&mut self, game: &str) {
        let taken = game::request_file().with_extension("taken");
        if fs::rename(game::request_file(), &taken).is_ok() {
            for line in fs::read_to_string(&taken).unwrap_or_default().lines() { self.request(game, line); }
            let _ = fs::remove_file(&taken);
        }
        let state = self.state(game);
        if state != self.written {
            let tmp = game::state_file().with_extension("tmp");
            if fs::write(&tmp, &state).is_ok() && fs::rename(tmp, game::state_file()).is_ok() { self.written = state; }
        }
    }
}

fn main() -> Result<(), slint::PlatformError> {
    let root = game::root_dir();
    let mut argv = env::args().skip(1);
    let direct = argv.next().filter(|k| game::info(k).is_some());
    let extra: Vec<String> = argv.collect();
    let app = App::new()?;
    let games: Vec<Game> = GAMES.iter()
        .map(|&(key, art)| Game {
            key: key.into(),
            name: config::title(key).into(),
            folder: format!("Folder: {}", config::game_folder(key)).into(),
            art: png(art),
        })
        .collect();
    app.set_games(ModelRc::new(VecModel::from(games)));

    // the running game
    let child: Rc<RefCell<Option<(Child, String)>>> = Rc::default();
    let menu = Rc::new(RefCell::new(Menu {
        conf: Config::load(), online: Arc::default(), sharing: None, written: String::new(),
    }));
    let quit_after = Rc::new(std::cell::Cell::new(direct.is_some()));

    let start = {
        let (weak, root, child, menu) = (app.as_weak(), root.clone(), child.clone(), menu.clone());
        Rc::new(move |key: &str, extra: &[String]| {
            let Some(app) = weak.upgrade() else { return false };
            let mut child = child.borrow_mut();
            if child.is_some() {
                app.set_status("A game is already running.".into());
                return false;
            }
            menu.borrow_mut().written.clear();
            match game::start(&root, key, extra) {
                Ok(c) => { *child = Some((c, key.into())); app.set_status("Running...".into()); let _ = app.window().hide(); true }
                Err(e) => { app.set_status(e.into()); false }
            }
        })
    };
    let run = start.clone();
    app.on_play(move |key| { run(&key, &[]); });

    // watches the game: the requests of its menu, and its end
    let timer = slint::Timer::default();
    let (weak, running, quit, again) = (app.as_weak(), child.clone(), quit_after.clone(), start.clone());
    timer.start(slint::TimerMode::Repeated, std::time::Duration::from_millis(300), move || {
        let Some(app) = weak.upgrade() else { return };
        if let Some((_, key)) = running.borrow().as_ref() { menu.borrow_mut().serve(key); }
        let ended = running.borrow_mut().as_mut().and_then(|c| c.0.try_wait().ok().flatten());
        let Some(code) = ended else { return };
        let game = running.borrow_mut().take().map(|c| c.1).unwrap_or_default();
        menu.borrow_mut().sharing = None;
        // "Single player" or "Multiplayer" was chosen inside the game
        if let Some(next) = game::take_switch() {
            if again(&next, &[]) { return; }
        } else if quit.replace(false) && code.success() {
            let _ = slint::quit_event_loop();
            return;
        } else {
            app.set_status(if code.success() { "".into() } else { format!("The game stopped. See {}", config::log_file(&game).display()).into() });
        }
        let _ = app.window().show();
    });

    // keeps the event loop alive while the window is hidden
    match &direct {
        Some(key) if start(key, &extra) => {}
        _ => { quit_after.set(false); app.show()?; }
    }
    app.on_close_window(|| { let _ = slint::quit_event_loop(); });   // the X of our own title bar
    app.window().on_close_requested(|| { let _ = slint::quit_event_loop(); slint::CloseRequestResponse::HideWindow });
    slint::run_event_loop_until_quit()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn address_cannot_carry_commands() {
        assert_eq!(clean_address(" 1.2.3.4:27960; quit\n"), "1.2.3.4:27960quit");
    }
}
