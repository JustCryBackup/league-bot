#include <dpp/dpp.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <random>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <algorithm>

using json = nlohmann::json;
using namespace dpp;

// ============================================================
// CONFIGURATION STRUCTURES
// ============================================================

struct Config {
    std::string token;
    std::string admin_role_id;
    std::string manager_role_id;
    std::string guild_id;
};

struct Player {
    std::string id;
    std::string name;
    std::string franchise;
    std::string role = "Player";
    int wins = 0;
    int losses = 0;
    int rating = 1000;
    bool is_lft = false;
};

struct Franchise {
    std::string id;
    std::string name;
    std::string owner_id;
    std::vector<std::string> players;
    std::vector<std::string> managers;
    int budget = 1000;
    int wins = 0;
    int losses = 0;
    bool is_lfp = false;
};

struct Offer {
    std::string id;
    std::string from_franchise;
    std::string to_franchise;
    std::string player_id;
    int amount;
    std::string status;
};

// ============================================================
// GLOBAL STATE
// ============================================================

std::map<std::string, Player> players;
std::map<std::string, Franchise> franchises;
std::map<std::string, Offer> offers;
Config config;
std::string bot_prefix = "/";

// ============================================================
// FILE IO
// ============================================================

void load_config() {
    std::ifstream f("config.json");
    if (f.is_open()) {
        json data = json::parse(f);
        config.token = data["token"];
        config.admin_role_id = data["admin_role_id"];
        config.manager_role_id = data["manager_role_id"];
        config.guild_id = data["guild_id"];
    }
}

void save_data() {
    json data;
    
    for (auto& [id, player] : players) {
        data["players"][id] = {
            {"name", player.name},
            {"franchise", player.franchise},
            {"role", player.role},
            {"wins", player.wins},
            {"losses", player.losses},
            {"rating", player.rating},
            {"is_lft", player.is_lft}
        };
    }
    
    for (auto& [id, franchise] : franchises) {
        data["franchises"][id] = {
            {"name", franchise.name},
            {"owner_id", franchise.owner_id},
            {"players", franchise.players},
            {"managers", franchise.managers},
            {"budget", franchise.budget},
            {"wins", franchise.wins},
            {"losses", franchise.losses},
            {"is_lfp", franchise.is_lfp}
        };
    }
    
    for (auto& [id, offer] : offers) {
        data["offers"][id] = {
            {"from_franchise", offer.from_franchise},
            {"to_franchise", offer.to_franchise},
            {"player_id", offer.player_id},
            {"amount", offer.amount},
            {"status", offer.status}
        };
    }
    
    std::ofstream f("data.json");
    f << data.dump(4);
}

void load_data() {
    std::ifstream f("data.json");
    if (!f.is_open()) return;
    
    json data = json::parse(f);
    
    if (data.contains("players")) {
        for (auto& [id, p] : data["players"].items()) {
            Player player;
            player.id = id;
            player.name = p["name"];
            player.franchise = p.value("franchise", "");
            player.role = p.value("role", "Player");
            player.wins = p.value("wins", 0);
            player.losses = p.value("losses", 0);
            player.rating = p.value("rating", 1000);
            player.is_lft = p.value("is_lft", false);
            players[id] = player;
        }
    }
    
    if (data.contains("franchises")) {
        for (auto& [id, f] : data["franchises"].items()) {
            Franchise franchise;
            franchise.id = id;
            franchise.name = f["name"];
            franchise.owner_id = f["owner_id"];
            franchise.players = f.value("players", std::vector<std::string>{});
            franchise.managers = f.value("managers", std::vector<std::string>{});
            franchise.budget = f.value("budget", 1000);
            franchise.wins = f.value("wins", 0);
            franchise.losses = f.value("losses", 0);
            franchise.is_lfp = f.value("is_lfp", false);
            franchises[id] = franchise;
        }
    }
    
    if (data.contains("offers")) {
        for (auto& [id, o] : data["offers"].items()) {
            Offer offer;
            offer.id = id;
            offer.from_franchise = o["from_franchise"];
            offer.to_franchise = o["to_franchise"];
            offer.player_id = o["player_id"];
            offer.amount = o["amount"];
            offer.status = o["status"];
            offers[id] = offer;
        }
    }
}

// ============================================================
// HELPER FUNCTIONS
// ============================================================

std::string generate_id() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(100000, 999999);
    return std::to_string(dis(gen));
}

bool has_role(const dpp::user& user, dpp::guild_member& member, const std::string& role_id) {
    for (auto& role : member.get_roles()) {
        if (std::to_string(role) == role_id) {
            return true;
        }
    }
    return false;
}

bool is_admin(const std::string& user_id, dpp::guild_member& member) {
    return has_role(dpp::user(), member, config.admin_role_id);
}

bool is_manager(const std::string& user_id, dpp::guild_member& member) {
    return has_role(dpp::user(), member, config.manager_role_id) || is_admin(user_id, member);
}

bool is_franchise_owner(const std::string& user_id, const std::string& franchise_id) {
    if (franchises.find(franchise_id) == franchises.end()) return false;
    return franchises[franchise_id].owner_id == user_id;
}

bool is_franchise_manager(const std::string& user_id, const std::string& franchise_id) {
    if (franchises.find(franchise_id) == franchises.end()) return false;
    auto& managers = franchises[franchise_id].managers;
    return std::find(managers.begin(), managers.end(), user_id) != managers.end();
}

bool can_manage_franchise(const std::string& user_id, const std::string& franchise_id, dpp::guild_member& member) {
    if (is_admin(user_id, member)) return true;
    if (is_franchise_owner(user_id, franchise_id)) return true;
    if (is_franchise_manager(user_id, franchise_id)) return true;
    return false;
}

// ============================================================
// COMMAND HANDLERS
// ============================================================

void handle_sign(const dpp::slashcommand_t& event) {
    std::string player_name = std::get<std::string>(event.get_parameter("name"));
    std::string user_id = std::to_string(event.command.usr.id);
    
    if (players.find(user_id) != players.end()) {
        event.reply("❌ You are already signed up!");
        return;
    }
    
    Player player;
    player.id = user_id;
    player.name = player_name;
    player.rating = 1000;
    player.is_lft = false;
    players[user_id] = player;
    save_data();
    
    event.reply("✅ Signed up successfully! Welcome " + player_name + "!");
}

void handle_buy(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    int amount = std::get<int64_t>(event.get_parameter("amount"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id, player_id, amount](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to buy players for this franchise!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        if (players.find(player_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        if (players[player_id].franchise != "") {
            event.reply("❌ Player is already on a franchise!");
            return;
        }
        
        if (franchises[franchise_id].budget < amount) {
            event.reply("❌ Not enough budget! Available: " + std::to_string(franchises[franchise_id].budget));
            return;
        }
        
        franchises[franchise_id].budget -= amount;
        franchises[franchise_id].players.push_back(player_id);
        players[player_id].franchise = franchise_id;
        save_data();
        
        event.reply("✅ " + players[player_id].name + " signed to " + franchises[franchise_id].name + " for " + std::to_string(amount) + " coins!");
    });
}

void handle_offer(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string from_franchise = std::get<std::string>(event.get_parameter("from"));
    std::string to_franchise = std::get<std::string>(event.get_parameter("to"));
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    int amount = std::get<int64_t>(event.get_parameter("amount"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, from_franchise, to_franchise, player_id, amount](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, from_franchise, member)) {
            event.reply("❌ You don't have permission to make offers for this franchise!");
            return;
        }
        
        if (franchises.find(from_franchise) == franchises.end() || franchises.find(to_franchise) == franchises.end()) {
            event.reply("❌ One or both franchises not found!");
            return;
        }
        
        if (players.find(player_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        if (players[player_id].franchise != from_franchise) {
            event.reply("❌ Player is not on your franchise!");
            return;
        }
        
        if (amount > franchises[from_franchise].budget) {
            event.reply("❌ Not enough budget!");
            return;
        }
        
        std::string offer_id = generate_id();
        Offer offer;
        offer.id = offer_id;
        offer.from_franchise = from_franchise;
        offer.to_franchise = to_franchise;
        offer.player_id = player_id;
        offer.amount = amount;
        offer.status = "pending";
        offers[offer_id] = offer;
        save_data();
        
        event.reply("✅ Offer #" + offer_id + " sent to " + franchises[to_franchise].name + " for " + players[player_id].name + " (" + std::to_string(amount) + " coins)");
    });
}

void handle_release(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, player_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (players.find(player_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        std::string franchise_id = players[player_id].franchise;
        if (franchise_id == "") {
            event.reply("❌ Player is not on any franchise!");
            return;
        }
        
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to release this player!");
            return;
        }
        
        auto& player_list = franchises[franchise_id].players;
        player_list.erase(std::remove(player_list.begin(), player_list.end(), player_id), player_list.end());
        players[player_id].franchise = "";
        save_data();
        
        event.reply("✅ " + players[player_id].name + " has been released from " + franchises[franchise_id].name);
    });
}

void handle_demand(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    
    if (players.find(user_id) == players.end()) {
        event.reply("❌ You are not signed up! Use `/sign` first.");
        return;
    }
    
    if (players[user_id].franchise == "") {
        event.reply("❌ You are not on any team!");
        return;
    }
    
    std::string franchise_id = players[user_id].franchise;
    std::string player_name = players[user_id].name;
    
    // Remove player from franchise immediately
    auto& player_list = franchises[franchise_id].players;
    player_list.erase(std::remove(player_list.begin(), player_list.end(), user_id), player_list.end());
    players[user_id].franchise = "";
    players[user_id].is_lft = true;
    
    save_data();
    
    event.reply("🚪 **" + player_name + " has demanded to leave " + 
                franchises[franchise_id].name + " and has been released immediately!**");
}

void handle_view_budgets(const dpp::slashcommand_t& event) {
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    if (franchises.find(franchise_id) == franchises.end()) {
        event.reply("❌ Franchise not found!");
        return;
    }
    
    Franchise& f = franchises[franchise_id];
    std::string response = "💰 **" + f.name + " Budget**\n";
    response += "Budget: " + std::to_string(f.budget) + " coins\n";
    response += "Players: " + std::to_string(f.players.size()) + "\n";
    response += "Wins: " + std::to_string(f.wins) + "\n";
    response += "Losses: " + std::to_string(f.losses) + "\n";
    
    event.reply(response);
}

void handle_add_budgets(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    int amount = std::get<int64_t>(event.get_parameter("amount"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id, amount](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, member)) {
            event.reply("❌ Only admins can add budgets!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        franchises[franchise_id].budget += amount;
        save_data();
        event.reply("✅ Added " + std::to_string(amount) + " coins to " + franchises[franchise_id].name + " (New budget: " + std::to_string(franchises[franchise_id].budget) + ")");
    });
}

void handle_lft(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    
    if (players.find(user_id) == players.end()) {
        event.reply("❌ You are not signed up! Use `/sign` first.");
        return;
    }
    
    players[user_id].is_lft = !players[user_id].is_lft;
    save_data();
    
    if (players[user_id].is_lft) {
        event.reply("✅ " + players[user_id].name + " is now **Looking For Team**!");
    } else {
        event.reply("✅ " + players[user_id].name + " is no longer Looking For Team.");
    }
}

void handle_lfp(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to manage this franchise!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        franchises[franchise_id].is_lfp = !franchises[franchise_id].is_lfp;
        save_data();
        
        if (franchises[franchise_id].is_lfp) {
            event.reply("✅ " + franchises[franchise_id].name + " is now **Looking For Players**!");
        } else {
            event.reply("✅ " + franchises[franchise_id].name + " is no longer Looking For Players.");
        }
    });
}

void handle_appoint(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string manager_id = std::get<std::string>(event.get_parameter("manager"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id, manager_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, member)) {
            event.reply("❌ Only admins can appoint managers!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        if (players.find(manager_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        auto& managers = franchises[franchise_id].managers;
        if (std::find(managers.begin(), managers.end(), manager_id) != managers.end()) {
            event.reply("❌ Player is already a manager!");
            return;
        }
        
        managers.push_back(manager_id);
        players[manager_id].role = "Manager";
        save_data();
        event.reply("✅ " + players[manager_id].name + " is now a manager of " + franchises[franchise_id].name + "!");
    });
}

void handle_disband(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, member)) {
            event.reply("❌ Only admins can disband franchises!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        for (auto& player_id : franchises[franchise_id].players) {
            if (players.find(player_id) != players.end()) {
                players[player_id].franchise = "";
            }
        }
        
        franchises.erase(franchise_id);
        save_data();
        event.reply("✅ Franchise disbanded successfully!");
    });
}

void handle_roster_swap(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string player1_id = std::get<std::string>(event.get_parameter("player1"));
    std::string player2_id = std::get<std::string>(event.get_parameter("player2"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, franchise_id, player1_id, player2_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to manage this franchise!");
            return;
        }
        
        if (franchises.find(franchise_id) == franchises.end()) {
            event.reply("❌ Franchise not found!");
            return;
        }
        
        if (players.find(player1_id) == players.end() || players.find(player2_id) == players.end()) {
            event.reply("❌ One or both players not found!");
            return;
        }
        
        std::string temp_role = players[player1_id].role;
        players[player1_id].role = players[player2_id].role;
        players[player2_id].role = temp_role;
        save_data();
        
        event.reply("✅ Swapped roles between " + players[player1_id].name + " and " + players[player2_id].name + "!");
    });
}

void handle_roster(const dpp::slashcommand_t& event) {
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    if (franchises.find(franchise_id) == franchises.end()) {
        event.reply("❌ Franchise not found!");
        return;
    }
    
    Franchise& f = franchises[franchise_id];
    std::string response = "📋 **" + f.name + " Roster**\n";
    response += "Owner: <@" + f.owner_id + ">\n";
    response += "Budget: " + std::to_string(f.budget) + " coins\n\n";
    response += "**Managers:**\n";
    
    if (f.managers.empty()) {
        response += "No managers.\n";
    } else {
        for (auto& manager_id : f.managers) {
            if (players.find(manager_id) != players.end()) {
                response += "- " + players[manager_id].name + " (Manager)\n";
            }
        }
    }
    
    response += "\n**Players:**\n";
    if (f.players.empty()) {
        response += "No players on this franchise.\n";
    } else {
        for (auto& player_id : f.players) {
            if (players.find(player_id) != players.end()) {
                std::string role = players[player_id].role;
                if (role == "Manager" || role == "Assistant Manager") {
                    continue; // Already shown above
                }
                response += "- " + players[player_id].name + " (Rating: " + std::to_string(players[player_id].rating) + ")\n";
            }
        }
    }
    
    event.reply(response);
}

void handle_promote(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, player_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, member) && !is_manager(user_id, member)) {
            event.reply("❌ Only admins and managers can promote players!");
            return;
        }
        
        if (players.find(player_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        if (players[player_id].franchise == "") {
            event.reply("❌ Player is not on any team!");
            return;
        }
        
        std::string franchise_id = players[player_id].franchise;
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to manage this team!");
            return;
        }
        
        // PROMOTE: Add player to managers list (Assistant Manager)
        auto& managers = franchises[franchise_id].managers;
        if (std::find(managers.begin(), managers.end(), player_id) != managers.end()) {
            event.reply("❌ " + players[player_id].name + " is already a manager!");
            return;
        }
        
        managers.push_back(player_id);
        players[player_id].role = "Assistant Manager";
        save_data();
        
        event.reply("⬆️ **" + players[player_id].name + " has been promoted to Assistant Manager of " + 
                    franchises[franchise_id].name + "!**");
    });
}

void handle_demote(const dpp::slashcommand_t& event) {
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(config.guild_id, user_id, [event, user_id, player_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, member) && !is_manager(user_id, member)) {
            event.reply("❌ Only admins and managers can demote players!");
            return;
        }
        
        if (players.find(player_id) == players.end()) {
            event.reply("❌ Player not found!");
            return;
        }
        
        if (players[player_id].franchise == "") {
            event.reply("❌ Player is not on any team!");
            return;
        }
        
        std::string franchise_id = players[player_id].franchise;
        if (!can_manage_franchise(user_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to manage this team!");
            return;
        }
        
        // DEMOTE: Remove player from managers list
        auto& managers = franchises[franchise_id].managers;
        auto it = std::find(managers.begin(), managers.end(), player_id);
        if (it == managers.end()) {
            event.reply("❌ " + players[player_id].name + " is not a manager!");
            return;
        }
        
        managers.erase(it);
        players[player_id].role = "Player";
        save_data();
        
        event.reply("⬇️ **" + players[player_id].name + " has been demoted to Player on " + 
                    franchises[franchise_id].name + "!**");
    });
}

void handle_help(const dpp::slashcommand_t& event) {
    std::string help_text = 
        "📚 **Franchise Bot Commands**\n\n"
        "**Player Commands:**\n"
        "`/sign <name>` - Sign up as a player\n"
        "`/lft` - Toggle Looking For Team status\n"
        "`/demand` - Demand to leave your team immediately\n\n"
        
        "**Team Management (Manager/Owner):**\n"
        "`/buy <franchise> <player> <amount>` - Buy a player\n"
        "`/offer <from> <to> <player> <amount>` - Make a transfer offer\n"
        "`/release <player>` - Release a player from your team\n"
        "`/lfp <franchise>` - Toggle Looking For Players\n"
        "`/promote <player>` - Promote to Assistant Manager\n"
        "`/demote <player>` - Demote back to Player\n"
        "`/roster_swap <franchise> <player1> <player2>` - Swap roles\n\n"
        
        "**Admin Only:**\n"
        "`/add_budgets <franchise> <amount>` - Add budget\n"
        "`/appoint <franchise> <manager>` - Appoint a manager\n"
        "`/disband <franchise>` - Disband a team\n\n"
        
        "**General:**\n"
        "`/roster <franchise>` - View team roster\n"
        "`/view_budgets <franchise>` - View team budget\n"
        "`/help` - Show this message";
    
    event.reply(help_text);
}

// ============================================================
// MAIN
// ============================================================

int main() {
    load_config();
    load_data();
    
    dpp::cluster bot(config.token);
    
    bot.on_log(dpp::utility::cout_logger());
    
    bot.on_ready([&bot](const dpp::ready_t& event) {
        std::cout << "✅ Bot is online!" << std::endl;
        
        if (dpp::run_once<struct register_bot_commands>()) {
            std::vector<dpp::slashcommand> commands;
            
            commands.push_back(dpp::slashcommand("sign", "Sign up as a player", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "name", "Your player name", true)));
            
            commands.push_back(dpp::slashcommand("buy", "Buy a player for your franchise", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise", "Franchise ID", true))
                .add_option(dpp::command_option(dpp::co_string, "player", "Player ID", true))
                .add_option(dpp::command_option(dpp::co_integer, "amount", "Amount to pay", true)));
            
            commands.push_back(dpp::slashcommand("offer", "Make a transfer offer", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "from", "Your franchise ID", true))
                .add_option(dpp::command_option(dpp::co_string, "to", "Target franchise ID", true))
                .add_option(dpp::command_option(dpp::co_string, "player", "Player ID", true))
                .add_option(dpp::command_option(dpp::co_integer, "amount", "Offer amount", true)));
            
            commands.push_back(dpp::slashcommand("release", "Release a player", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "player", "Player ID", true)));
            
            commands.push_back(dpp::slashcommand("demand", "Demand to leave your team immediately", bot.me.id));
            
            commands.push_back(dpp::slashcommand("view_budgets", "View franchise budget", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise", "Franchise ID", true)));
            
            commands.push_back(dpp::slashcommand("add_budgets", "Add budget to a franchise (Admin only)", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise", "Franchise ID", true))
                .add_option(dpp::command_option(dpp::co_integer, "amount", "Amount to add", true)));
            
            commands.push_back(dpp::slashcommand("lft", "Toggle Looking For Team status", bot.me.id));
            
            commands.push_back(dpp::slashcommand("lfp", "Toggle Looking For Players status", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise", "Franchise ID", true)));
            
            commands.push_back(dpp::slashcommand("appoint", "Appoint a manager (Admin only)", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise", "Franchise ID", true))
                .add_option(dpp::command_option(dpp::co_string, "manager", "Manager ID", true)));
            
            commands.push_back(dpp::slashcommand("disband", "Disband a franchise (Admin only)", bot.me.id)
                .add_option(dpp::command_option(dpp::co_string, "franchise