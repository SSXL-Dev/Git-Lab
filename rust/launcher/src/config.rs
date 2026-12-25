// Launcher settings, stored in launcher.json.
use serde_json::{Map, Value};
use std::{fs, path::PathBuf};

/// Documents/WolfCore-Engine, the same place as on Android. Without a Documents folder: the user data folder.
pub fn base() -> PathBuf {
    // a Linux without user-dirs settings reports no Documents folder even when ~/Documents is there
    dirs::document_dir().or_else(|| dirs::home_dir().map(|h| h.join("Documents"))).filter(|d| d.is_dir())
        .or_else(dirs::data_dir).unwrap_or_default().join("WolfCore-Engine")
}

/// Launcher settings.
pub fn dir() -> PathBuf { base().join("config") }

/// The name of a game, also the name of its folder.
pub fn title(key: &str) -> &'static str {
    match key { "sp" => "ioRTCW-SP", "mp" => "ioRTCW-MP", _ => "RTCW-COOP" }
}

/// The folder of the game files a game uses.
pub fn game_folder(key: &str) -> &'static str { if key == "coop" { "coopmain" } else { "main" } }

/// Documents/WolfCore-Engine/<game>: the settings (config) and the engine.log of one game.
pub fn game_dir(key: &str) -> PathBuf { base().join(title(key)) }

pub fn log_file(key: &str) -> PathBuf { game_dir(key).join("engine.log") }

pub struct Config(Map<String, Value>);

impl Config {
    /// Saved servers, newest first: (name, address). The name may be empty.
    pub fn saved(&self, k: &str) -> Vec<(String, String)> {
        self.text(&format!("{k}_recent"), "").lines()
            .map(|l| l.split_once('\t').map(|(n, a)| (n.into(), a.into())).unwrap_or((String::new(), l.into())))
            .collect()
    }
    pub fn set_saved(&mut self, k: &str, list: &[(String, String)]) {
        let text: Vec<String> = list.iter().take(12).map(|(n, a)| format!("{n}\t{a}")).collect();
        self.set(&format!("{k}_recent"), text.join("\n").into());
        self.save();
    }
    /// A joined server goes to the top; a name given before is kept.
    pub fn add_saved(&mut self, k: &str, address: &str) {
        let mut list = self.saved(k);
        let name = list.iter().find(|s| s.1 == address).map(|s| s.0.clone()).unwrap_or_default();
        list.retain(|s| s.1 != address);
        list.insert(0, (name, address.into()));
        self.set_saved(k, &list);
    }
    pub fn load() -> Self {
        Config(fs::read_to_string(dir().join("launcher.json")).ok()
            .and_then(|s| serde_json::from_str(&s).ok()).unwrap_or_default())
    }
    pub fn save(&self) {
        let _ = fs::create_dir_all(dir());
        let _ = fs::write(dir().join("launcher.json"), Value::Object(self.0.clone()).to_string());
    }
    pub fn set(&mut self, key: &str, value: Value) { self.0.insert(key.into(), value); }
    pub fn text(&self, key: &str, default: &str) -> String { self.0.get(key).and_then(Value::as_str).unwrap_or(default).into() }
}
