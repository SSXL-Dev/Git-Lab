// no console window behind the launcher on Windows
#![cfg_attr(windows, windows_subsystem = "windows")]
// the old mingw linker of the build machine prints "corrupt .drectve at end of def file"; the program is fine
#![cfg_attr(windows, allow(linker_messages))]
// Desktop launcher of Linux and Windows.
//   WolfCore-Engine                 the window with the three games (and their servers; F10 in the game)
//   WolfCore-Engine sp|mp|coop ...  start a game directly (extra arguments go to the engine)
use slint::{Image, ModelRc, VecModel};
use std::{env, fs, process::Child, rc::Rc, cell::RefCell};

slint::include_modules!();
mod config;
mod game;
mod online;
mod servers;
use config::Config;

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
    let conf = Rc::new(RefCell::new(Config::load()));

    // the running game, and the game shared online from here
    let child: Rc<RefCell<Option<(Child, String)>>> = Rc::default();
    let sharing: Rc<RefCell<Option<online::Host>>> = Rc::default();
    let quit_after = Rc::new(std::cell::Cell::new(direct.is_some()));

    // one way to start a game, or to send the running one to a server
    let start = {
        let (weak, root, child) = (app.as_weak(), root.clone(), child.clone());
        Rc::new(move |key: &str, extra: &[String]| {
            let Some(app) = weak.upgrade() else { return false };
            let mut child = child.borrow_mut();
            if let Some((_, running)) = child.as_ref() {
                if running == key && extra.first().is_some_and(|a| a == "+connect") {
                    if let Err(e) = game::command(&format!("connect {}", extra[1])) { app.set_status(e.to_string().into()); return false; }
                    let _ = app.window().hide();
                    return true;
                }
                app.set_status("A game is already running.".into());
                return false;
            }
            match game::start(&root, key, extra) {
                Ok(c) => { *child = Some((c, key.into())); app.set_status("Running...".into()); let _ = app.window().hide(); true }
                Err(e) => { app.set_status(e.into()); false }
            }
        })
    };
    let run = start.clone();
    app.on_play(move |key| { run(&key, &[]); });

    // the saved list on the page
    let show_saved = {
        let (weak, c) = (app.as_weak(), conf.clone());
        Rc::new(move || {
            let Some(app) = weak.upgrade() else { return };
            let rows: Vec<Server> = c.borrow().saved(&app.get_game_key()).into_iter().map(|(name, address)| Server {
                title: if name.is_empty() { address.clone() } else { name.clone() }.into(),
                detail: if name.is_empty() { "".into() } else { address.clone().into() },
                address: address.into(),
                name: name.into(),
            }).collect();
            app.set_saved(ModelRc::new(VecModel::from(rows)));
        })
    };
    let (weak, saved, relay) = (app.as_weak(), show_saved.clone(), conf.clone());
    app.on_open_servers(move |key, name| {
        let Some(app) = weak.upgrade() else { return };
        app.set_my_address(servers::local_address().map(|a| a.to_string()).unwrap_or_default().into());
        app.set_relay(relay.borrow().text("relay", "").into());
        app.set_game_key(key);
        app.set_game_name(name);
        app.set_editing(-1);
        app.set_status("".into());
        app.set_page(1);
        saved();
        app.invoke_search();
    });
    let weak = app.as_weak();
    app.on_search(move || {
        let Some(app) = weak.upgrade() else { return };
        app.set_searching(true);
        app.set_servers(ModelRc::default());
        let weak = app.as_weak();
        std::thread::spawn(move || {
            let found = servers::scan();
            let _ = weak.upgrade_in_event_loop(move |app| {
                let rows: Vec<Server> = found.into_iter().map(|f| Server {
                    title: if f.host.is_empty() { f.address.clone() } else { f.host }.into(),
                    detail: format!("{}  {}/{}  {}", f.map, f.clients, f.max, f.address).trim().into(),
                    address: f.address.into(),
                    name: "".into(),
                }).collect();
                app.set_servers(ModelRc::new(VecModel::from(rows)));
                app.set_searching(false);
            });
        });
    });
    let (weak, c, go) = (app.as_weak(), conf.clone(), start.clone());
    app.on_join(move |raw| {
        let Some(app) = weak.upgrade() else { return };
        let address = servers::clean_address(&raw);
        if address.is_empty() { app.set_status("Write an address first.".into()); return; }
        let key = app.get_game_key();
        c.borrow_mut().add_saved(&key, &address);
        go(&key, &["+connect".into(), address]);
    });
    let (weak, c, saved) = (app.as_weak(), conf.clone(), show_saved.clone());
    app.on_change_saved(move |index, name, address, delete| {
        let Some(app) = weak.upgrade() else { return };
        let key = app.get_game_key();
        let mut list = c.borrow().saved(&key);
        let i = index as usize;
        let address = servers::clean_address(&address);
        if i < list.len() {
            if delete { list.remove(i); }
            else if !address.is_empty() { list[i] = (name.replace(['\t', '\n'], " ").trim().into(), address); }
            c.borrow_mut().set_saved(&key, &list);
        }
        app.set_editing(-1);
        saved();
    });

    // online: through the relay server
    let c = conf.clone();
    app.on_save_relay(move |address| {
        let mut c = c.borrow_mut();
        c.set("relay", address.trim().into());
        c.save();
    });
    let weak = app.as_weak();
    app.on_join_code(move |code| {
        let Some(app) = weak.upgrade() else { return };
        let (weak, relay) = (app.as_weak(), app.get_relay().to_string());
        app.set_status("Looking for the game...".into());
        std::thread::spawn(move || {
            let found = online::join(&relay, &code);
            let _ = weak.upgrade_in_event_loop(move |app| match found {
                Ok(Some(address)) => app.invoke_join(address.into()),
                Ok(None) => app.set_status("No game has this code.".into()),
                Err(e) => app.set_status(e.into()),
            });
        });
    });
    let weak = app.as_weak();
    app.on_list_online(move || {
        let Some(app) = weak.upgrade() else { return };
        let (weak, relay) = (app.as_weak(), app.get_relay().to_string());
        app.set_public_games(ModelRc::default());
        app.set_status("Searching...".into());
        std::thread::spawn(move || {
            let found = online::list(&relay);
            let _ = weak.upgrade_in_event_loop(move |app| match found {
                Ok(rooms) => {
                    app.set_status(if rooms.is_empty() { "No public games now.".into() } else { "".into() });
                    let rows: Vec<Server> = rooms.into_iter().map(|r| Server {
                        title: r.name.into(), detail: format!("{} playing", r.players).into(), address: r.address.into(), name: "".into(),
                    }).collect();
                    app.set_public_games(ModelRc::new(VecModel::from(rows)));
                }
                Err(e) => app.set_status(e.into()),
            });
        });
    });
    let (weak, host) = (app.as_weak(), sharing.clone());
    app.on_create_code(move |name, public| {
        let Some(app) = weak.upgrade() else { return };
        let relay = app.get_relay().to_string();
        if relay.trim().is_empty() { app.set_status("Write the relay server address in the Online tab.".into()); return; }
        *host.borrow_mut() = Some(online::Host::start(relay, name.to_string(), public));
        app.set_hosting(true);
        app.set_status("".into());
        app.set_my_code("Creating...".into());
    });
    let (weak, host) = (app.as_weak(), sharing.clone());
    app.on_stop_sharing(move || {
        let Some(app) = weak.upgrade() else { return };
        *host.borrow_mut() = None;
        app.set_hosting(false);
    });

    // watches the game (F10, exit) and the shared code
    let timer = slint::Timer::default();
    let (weak, running, host, quit) = (app.as_weak(), child.clone(), sharing.clone(), quit_after.clone());
    timer.start(slint::TimerMode::Repeated, std::time::Duration::from_millis(300), move || {
        let Some(app) = weak.upgrade() else { return };
        if let Some(h) = host.borrow().as_ref() {
            let (code, error) = h.state();
            app.set_my_code(if !error.is_empty() { error.into() } else if code.is_empty() { "Creating...".into() } else { code.into() });
        }
        let key = running.borrow().as_ref().map(|c| c.1.clone());
        if let Some(key) = key {
            if fs::remove_file(game::menu_file()).is_ok() {
                let name = config::title(&key);
                let _ = app.window().show();
                app.invoke_open_servers(key.into(), name.into());
                return;
            }
        }
        let ended = running.borrow_mut().as_mut().and_then(|c| c.0.try_wait().ok().flatten());
        let Some(code) = ended else { return };
        let game = running.borrow_mut().take().map(|c| c.1).unwrap_or_default();
        *host.borrow_mut() = None;
        app.set_hosting(false);
        if quit.replace(false) && code.success() { let _ = slint::quit_event_loop(); return; }
        app.set_page(0);
        app.set_status(if code.success() { "".into() } else { format!("The game stopped. See {}", config::log_file(&game).display()).into() });
        let _ = app.window().show();
    });

    // keeps the event loop alive while the window is hidden
    match &direct {
        Some(key) if start(key, &extra) => {}
        _ => { quit_after.set(false); app.show()?; }
    }
    app.window().on_close_requested(|| { let _ = slint::quit_event_loop(); slint::CloseRequestResponse::HideWindow });
    slint::run_event_loop_until_quit()
}
