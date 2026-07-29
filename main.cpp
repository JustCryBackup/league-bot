#include <dpp/dpp.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <map>
#include <vector>
#include <algorithm>
#include <random>
#include <cstdlib>
#include <ctime>

using json = nlohmann::json;
using namespace dpp;

// ============================================================
// DATA STRUCTURES
// ============================================================

struct GuildConfig {
    std::string guild_id;
    std::string admin_role_id = "";
    std::string manager_role_id = "";
    std::string assistant_manager_role_id = "";
    std::string log_channel_id = "";
    std::string prefix = "/";
    bool is_setup = false;
};

struct Player {
    std::string id;
    std::string name;
    std::string guild_id;
    std::string franchise;
    std::string role = "Player";
    int rating = 1000;
    int wins = 0;
    int losses = 0;
    bool is_lft = false;
};

struct Franchise {
    std::string id;
    std::string guild_id;
    std::string name;
    std::string owner_id;
    std::vector<std::string> players;
    std::vector<std::string> managers;
    std::vector<std::string> assistant_managers;
    int budget = 1000;
    int wins = 0;
    int losses = 0;
    bool is_lfp = false;
};

struct Offer {
    std::string id;
    std::string guild_id;
    std::string from_franchise;
    std::string to_franchise;
    std::string player_id;
    int amount;
    std::string status;
};

// ============================================================
// GLOBAL STATE
// ============================================================

std::map<std::string, GuildConfig> guild_configs;
std::map<std::string, Player> players;
std::map<std::string, Franchise> franchises;
std::map<std::string, Offer> offers;

// ============================================================
// FILE IO
// ============================================================

void save_data() {
    json data;
    
    for (auto& [id, config] : guild_configs) {
        data["guild_configs"][id] = {
            {"admin_role_id", config.admin_role_id},
            {"manager_role_id", config.manager_role_id},
            {"assistant_manager_role_id", config.assistant_manager_role_id},
            {"log_channel_id", config.log_channel_id},
            {"prefix", config.prefix},
            {"is_setup", config.is_setup}
        };
    }
    
    for (auto& [id, player] : players) {
        data["players"][id] = {
            {"name", player.name},
            {"guild_id", player.guild_id},
            {"franchise", player.franchise},
            {"role", player.role},
            {"rating", player.rating},
            {"wins", player.wins},
            {"losses", player.losses},
            {"is_lft", player.is_lft}
        };
    }
    
    for (auto& [id, franchise] : franchises) {
        data["franchises"][id] = {
            {"guild_id", franchise.guild_id},
            {"name", franchise.name},
            {"owner_id", franchise.owner_id},
            {"players", franchise.players},
            {"managers", franchise.managers},
            {"assistant_managers", franchise.assistant_managers},
            {"budget", franchise.budget},
            {"wins", franchise.wins},
            {"losses", franchise.losses},
            {"is_lfp", franchise.is_lfp}
        };
    }
    
    for (auto& [id, offer] : offers) {
        data["offers"][id] = {
            {"guild_id", offer.guild_id},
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
    
    if (data.contains("guild_configs")) {
        for (auto& [id, config] : data["guild_configs"].items()) {
            GuildConfig gc;
            gc.guild_id = id;
            gc.admin_role_id = config.value("admin_role_id", "");
            gc.manager_role_id = config.value("manager_role_id", "");
            gc.assistant_manager_role_id = config.value("assistant_manager_role_id", "");
            gc.log_channel_id = config.value("log_channel_id", "");
            gc.prefix = config.value("prefix", "/");
            gc.is_setup = config.value("is_setup", false);
            guild_configs[id] = gc;
        }
    }
    
    if (data.contains("players")) {
        for (auto& [id, p] : data["players"].items()) {
            Player player;
            player.id = p["id"];
            player.name = p["name"];
            player.guild_id = p.value("guild_id", "");
            player.franchise = p.value("franchise", "");
            player.role = p.value("role", "Player");
            player.rating = p.value("rating", 1000);
            player.wins = p.value("wins", 0);
            player.losses = p.value("losses", 0);
            player.is_lft = p.value("is_lft", false);
            players[id] = player;
        }
    }
    
    if (data.contains("franchises")) {
        for (auto& [id, f] : data["franchises"].items()) {
            Franchise franchise;
            franchise.id = id;
            franchise.guild_id = f.value("guild_id", "");
            franchise.name = f["name"];
            franchise.owner_id = f["owner_id"];
            franchise.players = f.value("players", std::vector<std::string>{});
            franchise.managers = f.value("managers", std::vector<std::string>{});
            franchise.assistant_managers = f.value("assistant_managers", std::vector<std::string>{});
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
            offer.guild_id = o.value("guild_id", "");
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

std::string get_player_key(const std::string& user_id, const std::string& guild_id) {
    return user_id + "_" + guild_id;
}

GuildConfig& get_guild_config(const std::string& guild_id) {
    if (guild_configs.find(guild_id) == guild_configs.end()) {
        GuildConfig gc;
        gc.guild_id = guild_id;
        gc.prefix = "/";
        guild_configs[guild_id] = gc;
    }
    return guild_configs[guild_id];
}

bool is_server_owner(const std::string& user_id, const std::string& guild_id, dpp::guild_member& member) {
    auto guild = member.get_guild();
    if (!guild) return false;
    return std::to_string(guild->owner_id) == user_id;
}

bool is_admin(const std::string& user_id, const std::string& guild_id, dpp::guild_member& member) {
    if (is_server_owner(user_id, guild_id, member)) return true;
    
    GuildConfig& config = get_guild_config(guild_id);
    if (config.admin_role_id.empty()) return false;
    
    for (auto& role : member.get_roles()) {
        if (std::to_string(role) == config.admin_role_id) {
            return true;
        }
    }
    return false;
}

bool is_manager(const std::string& user_id, const std::string& guild_id, dpp::guild_member& member) {
    GuildConfig& config = get_guild_config(guild_id);
    if (config.manager_role_id.empty()) return false;
    
    for (auto& role : member.get_roles()) {
        if (std::to_string(role) == config.manager_role_id) {
            return true;
        }
    }
    return false;
}

bool is_assistant_manager(const std::string& user_id, const std::string& guild_id, dpp::guild_member& member) {
    GuildConfig& config = get_guild_config(guild_id);
    if (config.assistant_manager_role_id.empty()) return false;
    
    for (auto& role : member.get_roles()) {
        if (std::to_string(role) == config.assistant_manager_role_id) {
            return true;
        }
    }
    return false;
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

bool is_franchise_assistant(const std::string& user_id, const std::string& franchise_id) {
    if (franchises.find(franchise_id) == franchises.end()) return false;
    auto& assistants = franchises[franchise_id].assistant_managers;
    return std::find(assistants.begin(), assistants.end(), user_id) != assistants.end();
}

bool can_manage_franchise(const std::string& user_id, const std::string& guild_id, 
                          const std::string& franchise_id, dpp::guild_member& member) {
    if (is_admin(user_id, guild_id, member)) return true;
    if (is_franchise_owner(user_id, franchise_id)) return true;
    if (is_franchise_manager(user_id, franchise_id)) return true;
    if (is_franchise_assistant(user_id, franchise_id)) return true;
    return false;
}

bool is_bot_setup(const std::string& guild_id) {
    GuildConfig& config = get_guild_config(guild_id);
    return config.is_setup && !config.admin_role_id.empty();
}

// ============================================================
// COMMAND HANDLERS
// ============================================================

void handle_setup(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, guild_id, member)) {
            event.reply("❌ Only server owners and admins can set up the bot!");
            return;
        }
        
        std::string admin_role = std::get<std::string>(event.get_parameter("admin_role"));
        std::string manager_role = std::get<std::string>(event.get_parameter("manager_role"));
        std::string assistant_role = std::get<std::string>(event.get_parameter("assistant_role"));
        std::string log_channel = std::get<std::string>(event.get_parameter("log_channel"));
        std::string prefix = std::get<std::string>(event.get_parameter("prefix"));
        
        auto clean_mention = [](std::string& role) {
            if (role.find("<@&") != std::string::npos) {
                role = role.substr(3, role.find(">") - 3);
            }
        };
        
        clean_mention(admin_role);
        clean_mention(manager_role);
        clean_mention(assistant_role);
        clean_mention(log_channel);
        
        GuildConfig& config = get_guild_config(guild_id);
        config.admin_role_id = admin_role;
        config.manager_role_id = manager_role;
        config.assistant_manager_role_id = assistant_role;
        config.log_channel_id = log_channel;
        config.prefix = prefix;
        config.is_setup = true;
        save_data();
        
        event.reply("✅ **Bot setup complete!**\n"
                    "Admin Role: <@&" + admin_role + ">\n"
                    "Manager Role: <@&" + manager_role + ">\n"
                    "Assistant Manager Role: <@&" + assistant_role + ">\n"
                    "Log Channel: <#" + log_channel + ">\n"
                    "Prefix: `" + prefix + "`");
    });
}

void handle_help(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    GuildConfig& config = get_guild_config(guild_id);
    
    if (!config.is_setup) {
        event.reply("❌ Bot is not set up! An admin must run `/setup` first.");
        return;
    }
    
    std::string help_text = 
        "📚 **Franchise Bot Commands**\n\n"
        "**Setup (Admin only):**\n"
        "`/setup admin_role:<@role> manager_role:<@role> assistant_role:<@role> log_channel:<#channel> prefix:<prefix>`\n\n"
        "**Player Commands:**\n"
        "`/sign <name>` - Sign up as a player\n"
        "`/lft` - Toggle Looking For Team\n"
        "`/demand` - Demand to leave your team immediately\n\n"
        "**Team Management (Manager+):**\n"
        "`/create_franchise <name>` - Create a new franchise\n"
        "`/buy <franchise> <player> <amount>` - Buy a player\n"
        "`/offer <from> <to> <player> <amount>` - Transfer offer\n"
        "`/release <player>` - Release a player\n"
        "`/lfp <franchise>` - Toggle Looking For Players\n"
        "`/promote <player>` - Promote to Assistant Manager\n"
        "`/demote <player>` - Demote to Player\n"
        "`/roster_swap <franchise> <p1> <p2>` - Swap roles\n"
        "`/set_rating <player> <rating>` - Set player rating\n\n"
        "**Admin Only:**\n"
        "`/add_budgets <franchise> <amount>` - Add budget\n"
        "`/appoint <franchise> <manager>` - Appoint a manager\n"
        "`/disband <franchise>` - Disband a team\n\n"
        "**General:**\n"
        "`/roster <franchise>` - View roster\n"
        "`/view_budgets <franchise>` - View budget\n"
        "`/help` - Show this message";
    
    event.reply(help_text);
}

void handle_sign(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_name = std::get<std::string>(event.get_parameter("name"));
    std::string player_key = get_player_key(user_id, guild_id);
    
    if (!is_bot_setup(guild_id)) {
        event.reply("❌ Bot is not set up! An admin must run `/setup` first.");
        return;
    }
    
    if (players.find(player_key) != players.end()) {
        event.reply("❌ You are already signed up!");
        return;
    }
    
    Player player;
    player.id = player_key;
    player.name = player_name;
    player.guild_id = guild_id;
    player.rating = 1000;
    players[player_key] = player;
    save_data();
    
    event.reply("✅ Signed up successfully! Welcome " + player_name + "!");
}

void handle_lft(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_key = get_player_key(user_id, guild_id);
    
    if (players.find(player_key) == players.end()) {
        event.reply("❌ You are not signed up! Use `/sign` first.");
        return;
    }
    
    players[player_key].is_lft = !players[player_key].is_lft;
    save_data();
    
    if (players[player_key].is_lft) {
        event.reply("✅ " + players[player_key].name + " is now **Looking For Team**!");
    } else {
        event.reply("✅ " + players[player_key].name + " is no longer Looking For Team.");
    }
}

void handle_demand(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_key = get_player_key(user_id, guild_id);
    
    if (players.find(player_key) == players.end()) {
        event.reply("❌ You are not signed up!");
        return;
    }
    
    if (players[player_key].franchise == "") {
        event.reply("❌ You are not on any team!");
        return;
    }
    
    std::string franchise_id = players[player_key].franchise;
    std::string player_name = players[player_key].name;
    
    auto& player_list = franchises[franchise_id].players;
    player_list.erase(std::remove(player_list.begin(), player_list.end(), player_key), player_list.end());
    
    auto& managers = franchises[franchise_id].managers;
    managers.erase(std::remove(managers.begin(), managers.end(), player_key), managers.end());
    
    auto& assistants = franchises[franchise_id].assistant_managers;
    assistants.erase(std::remove(assistants.begin(), assistants.end(), player_key), assistants.end());
    
    players[player_key].franchise = "";
    players[player_key].role = "Player";
    players[player_key].is_lft = true;
    save_data();
    
    event.reply("🚪 **" + player_name + " has demanded to leave " + 
                franchises[franchise_id].name + " and has been released immediately!**");
}

void handle_create_franchise(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_name = std::get<std::string>(event.get_parameter("name"));
    std::string player_key = get_player_key(user_id, guild_id);
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, player_key, franchise_name](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_manager(user_id, guild_id, member) && !is_admin(user_id, guild_id, member)) {
            event.reply("❌ Only managers and admins can create franchises!");
            return;
        }
        
        if (players.find(player_key) == players.end()) {
            event.reply("❌ You are not signed up!");
            return;
        }
        
        for (auto& [id, franchise] : franchises) {
            if (franchise.guild_id == guild_id && franchise.name == franchise_name) {
                event.reply("❌ A franchise with that name already exists!");
                return;
            }
        }
        
        std::string franchise_id = generate_id();
        Franchise franchise;
        franchise.id = franchise_id;
        franchise.guild_id = guild_id;
        franchise.name = franchise_name;
        franchise.owner_id = player_key;
        franchise.budget = 1000;
        franchises[franchise_id] = franchise;
        save_data();
        
        event.reply("✅ **" + franchise_name + "** has been created! You are now the owner.");
    });
}

void handle_buy(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    int amount = std::get<int64_t>(event.get_parameter("amount"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, franchise_id, player_id, amount](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, guild_id, franchise_id, member)) {
            event.reply("❌ You don't have permission to manage this franchise!");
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
        
        if (players[player_id].guild_id != guild_id) {
            event.reply("❌ Player is not from this server!");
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
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string from_franchise = std::get<std::string>(event.get_parameter("from"));
    std::string to_franchise = std::get<std::string>(event.get_parameter("to"));
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    int amount = std::get<int64_t>(event.get_parameter("amount"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, from_franchise, to_franchise, player_id, amount](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, guild_id, from_franchise, member)) {
            event.reply("❌ You don't have permission to make offers!");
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
        offer.guild_id = guild_id;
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
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string player_id = std::get<std::string>(event.get_parameter("player"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, player_id](const dpp::confirmation_callback_t& cb) {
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
        
        if (!can_manage_franchise(user_id, guild_id, franchise_id, member)) {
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

void handle_lfp(const dpp::slashcommand_t& event) {
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, franchise_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, guild_id, franchise_id, member)) {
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
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string manager_id = std::get<std::string>(event.get_parameter("manager"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, franchise_id, manager_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, guild_id, member)) {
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
        
        if (players[manager_id].franchise != franchise_id) {
            event.reply("❌ Player is not on this franchise!");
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
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, franchise_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!is_admin(user_id, guild_id, member)) {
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
    std::string guild_id = std::to_string(event.command.guild_id);
    std::string user_id = std::to_string(event.command.usr.id);
    std::string franchise_id = std::get<std::string>(event.get_parameter("franchise"));
    std::string player1_id = std::get<std::string>(event.get_parameter("player1"));
    std::string player2_id = std::get<std::string>(event.get_parameter("player2"));
    
    cluster* bot = event.from->creator;
    bot->guild_member_get(guild_id, user_id, [event, guild_id, user_id, franchise_id, player1_id, player2_id](const dpp::confirmation_callback_t& cb) {
        if (cb.is_error()) {
            event.reply("❌ Could not verify permissions.");
            return;
        }
        dpp::guild_member member = std::get<dpp::guild_member>(cb.value);
        
        if (!can_manage_franchise(user_id, guild_id, franchise_id, member)) {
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
                response += "- "
