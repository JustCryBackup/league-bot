
  import discord
from discord.ext import commands
import json
import os
import random

# ============================================================
# CONFIG
# ============================================================

TOKEN = os.getenv("DISCORD_TOKEN")

if not TOKEN:
    print("❌ No DISCORD_TOKEN found! Set it as an environment variable.")
    exit(1)

intents = discord.Intents.all()
bot = commands.Bot(command_prefix="/", intents=intents)

# ============================================================
# DATA STORAGE
# ============================================================

DATA_FILE = "data.json"

def load_data():
    if os.path.exists(DATA_FILE):
        with open(DATA_FILE, "r") as f:
            return json.load(f)
    return {
        "players": {},
        "franchises": {},
        "offers": {},
        "guild_configs": {}
    }

def save_data(data):
    with open(DATA_FILE, "w") as f:
        json.dump(data, f, indent=4)

data = load_data()

# ============================================================
# HELPERS
# ============================================================

def get_player_key(user_id, guild_id):
    return f"{user_id}_{guild_id}"

def get_guild_config(guild_id):
    if guild_id not in data["guild_configs"]:
        data["guild_configs"][guild_id] = {
            "admin_role_id": "",
            "manager_role_id": "",
            "assistant_role_id": "",
            "log_channel_id": "",
            "prefix": "/",
            "is_setup": False
        }
        save_data(data)
    return data["guild_configs"][guild_id]

def is_admin(user_id, guild_id, member):
    config = get_guild_config(guild_id)
    if not config["is_setup"]:
        return False
    if str(guild_id) == str(member.guild.owner_id):
        return True
    if config["admin_role_id"]:
        for role in member.roles:
            if str(role.id) == config["admin_role_id"]:
                return True
    return False

def is_manager(user_id, guild_id, member):
    config = get_guild_config(guild_id)
    if not config["is_setup"]:
        return False
    if config["manager_role_id"]:
        for role in member.roles:
            if str(role.id) == config["manager_role_id"]:
                return True
    return is_admin(user_id, guild_id, member)

def can_manage_franchise(user_id, guild_id, franchise_id, member):
    if is_admin(user_id, guild_id, member):
        return True
    franchise = data["franchises"].get(franchise_id)
    if not franchise:
        return False
    if franchise["owner_id"] == get_player_key(user_id, guild_id):
        return True
    if get_player_key(user_id, guild_id) in franchise.get("managers", []):
        return True
    if get_player_key(user_id, guild_id) in franchise.get("assistant_managers", []):
        return True
    return False

# ============================================================
# COMMANDS
# ============================================================

@bot.event
async def on_ready():
    print(f"✅ Logged in as {bot.user}")
    print(f"✅ Bot is online and ready!")

@bot.slash_command(name="setup", description="Set up the bot for this server")
async def setup(
    ctx,
    admin_role: discord.Role,
    manager_role: discord.Role,
    assistant_role: discord.Role = None,
    log_channel: discord.TextChannel = None,
    prefix: str = "/"
):
    if not ctx.author.guild_permissions.administrator:
        await ctx.respond("❌ You need Administrator permission to set up the bot!")
        return
    
    config = get_guild_config(str(ctx.guild.id))
    config["admin_role_id"] = str(admin_role.id)
    config["manager_role_id"] = str(manager_role.id)
    config["assistant_role_id"] = str(assistant_role.id) if assistant_role else ""
    config["log_channel_id"] = str(log_channel.id) if log_channel else ""
    config["prefix"] = prefix
    config["is_setup"] = True
    save_data(data)
    
    response = "✅ **Bot setup complete!**\n"
    response += f"Admin Role: {admin_role.mention}\n"
    response += f"Manager Role: {manager_role.mention}\n"
    if assistant_role:
        response += f"Assistant Manager Role: {assistant_role.mention}\n"
    if log_channel:
        response += f"Log Channel: {log_channel.mention}\n"
    response += f"Prefix: `{prefix}`"
    
    await ctx.respond(response)

@bot.slash_command(name="help", description="Show all commands")
async def help_command(ctx):
    config = get_guild_config(str(ctx.guild.id))
    if not config["is_setup"]:
        await ctx.respond("❌ Bot is not set up! An admin must run `/setup` first.")
        return
    
    help_text = (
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
        "`/roster_swap <franchise> <p1> <p2>` - Swap roles\n\n"
        "**Admin Only:**\n"
        "`/add_budgets <franchise> <amount>` - Add budget\n"
        "`/appoint <franchise> <manager>` - Appoint a manager\n"
        "`/disband <franchise>` - Disband a team\n\n"
        "**General:**\n"
        "`/roster <franchise>` - View roster\n"
        "`/view_budgets <franchise>` - View budget\n"
        "`/help` - Show this message"
    )
    await ctx.respond(help_text)

@bot.slash_command(name="sign", description="Sign up as a player")
async def sign(ctx, name: str):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(user_id, guild_id)
    
    config = get_guild_config(guild_id)
    if not config["is_setup"]:
        await ctx.respond("❌ Bot is not set up! An admin must run `/setup` first.")
        return
    
    if player_key in data["players"]:
        await ctx.respond("❌ You are already signed up!")
        return
    
    data["players"][player_key] = {
        "name": name,
        "guild_id": guild_id,
        "franchise": "",
        "role": "Player",
        "rating": 1000,
        "wins": 0,
        "losses": 0,
        "is_lft": False
    }
    save_data(data)
    await ctx.respond(f"✅ Signed up successfully! Welcome {name}!")

@bot.slash_command(name="lft", description="Toggle Looking For Team")
async def lft(ctx):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(user_id, guild_id)
    
    if player_key not in data["players"]:
        await ctx.respond("❌ You are not signed up! Use `/sign` first.")
        return
    
    data["players"][player_key]["is_lft"] = not data["players"][player_key]["is_lft"]
    save_data(data)
    
    if data["players"][player_key]["is_lft"]:
        await ctx.respond(f"✅ {data['players'][player_key]['name']} is now **Looking For Team**!")
    else:
        await ctx.respond(f"✅ {data['players'][player_key]['name']} is no longer Looking For Team.")

@bot.slash_command(name="demand", description="Demand to leave your team immediately")
async def demand(ctx):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(user_id, guild_id)
    
    if player_key not in data["players"]:
        await ctx.respond("❌ You are not signed up!")
        return
    
    if data["players"][player_key]["franchise"] == "":
        await ctx.respond("❌ You are not on any team!")
        return
    
    franchise_id = data["players"][player_key]["franchise"]
    player_name = data["players"][player_key]["name"]
    franchise = data["franchises"][franchise_id]
    
    franchise["players"].remove(player_key)
    if player_key in franchise.get("managers", []):
        franchise["managers"].remove(player_key)
    if player_key in franchise.get("assistant_managers", []):
        franchise["assistant_managers"].remove(player_key)
    
    data["players"][player_key]["franchise"] = ""
    data["players"][player_key]["role"] = "Player"
    data["players"][player_key]["is_lft"] = True
    save_data(data)
    
    await ctx.respond(f"🚪 **{player_name} has demanded to leave {franchise['name']} and has been released immediately!**")

@bot.slash_command(name="create_franchise", description="Create a new franchise")
async def create_franchise(ctx, name: str):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(user_id, guild_id)
    
    member = ctx.author
    if not is_manager(user_id, guild_id, member):
        await ctx.respond("❌ Only managers and admins can create franchises!")
        return
    
    if player_key not in data["players"]:
        await ctx.respond("❌ You are not signed up!")
        return
    
    for fid, franchise in data["franchises"].items():
        if franchise["guild_id"] == guild_id and franchise["name"] == name:
            await ctx.respond("❌ A franchise with that name already exists!")
            return
    
    franchise_id = str(random.randint(100000, 999999))
    data["franchises"][franchise_id] = {
        "guild_id": guild_id,
        "name": name,
        "owner_id": player_key,
        "players": [],
        "managers": [],
        "assistant_managers": [],
        "budget": 1000,
        "wins": 0,
        "losses": 0,
        "is_lfp": False
    }
    save_data(data)
    
    await ctx.respond(f"✅ **{name}** has been created! You are now the owner.")

@bot.slash_command(name="buy", description="Buy a player for your franchise")
async def buy(ctx, franchise: str, player: discord.Member, amount: int):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(str(player.id), guild_id)
    
    member = ctx.author
    if not can_manage_franchise(user_id, guild_id, franchise, member):
        await ctx.respond("❌ You don't have permission to manage this franchise!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    if player_key not in data["players"]:
        await ctx.respond("❌ Player not found or not signed up!")
        return
    
    if data["players"][player_key]["franchise"] != "":
        await ctx.respond("❌ Player is already on a franchise!")
        return
    
    if data["franchises"][franchise]["budget"] < amount:
        await ctx.respond(f"❌ Not enough budget! Available: {data['franchises'][franchise]['budget']}")
        return
    
    data["franchises"][franchise]["budget"] -= amount
    data["franchises"][franchise]["players"].append(player_key)
    data["players"][player_key]["franchise"] = franchise
    save_data(data)
    
    await ctx.respond(f"✅ {data['players'][player_key]['name']} signed to {data['franchises'][franchise]['name']} for {amount} coins!")

@bot.slash_command(name="roster", description="View franchise roster")
async def roster(ctx, franchise: str):
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    f = data["franchises"][franchise]
    response = f"📋 **{f['name']} Roster**\n"
    response += f"Owner: <@{f['owner_id'].split('_')[0]}>\n"
    response += f"Budget: {f['budget']} coins\n\n"
    
    response += "**Managers:**\n"
    if not f["managers"]:
        response += "No managers.\n"
    else:
        for manager in f["managers"]:
            if manager in data["players"]:
                response += f"- {data['players'][manager]['name']}\n"
    
    response += "\n**Assistant Managers:**\n"
    if not f["assistant_managers"]:
        response += "No assistant managers.\n"
    else:
        for assistant in f["assistant_managers"]:
            if assistant in data["players"]:
                response += f"- {data['players'][assistant]['name']}\n"
    
    response += "\n**Players:**\n"
    if not f["players"]:
        response += "No players.\n"
    else:
        for player in f["players"]:
            if player in data["players"]:
                response += f"- {data['players'][player]['name']} (Rating: {data['players'][player]['rating']})\n"
    
    await ctx.respond(response)

@bot.slash_command(name="view_budgets", description="View franchise budget")
async def view_budgets(ctx, franchise: str):
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    f = data["franchises"][franchise]
    response = f"💰 **{f['name']} Budget**\n"
    response += f"Budget: {f['budget']} coins\n"
    response += f"Players: {len(f['players'])}\n"
    await ctx.respond(response)

@bot.slash_command(name="add_budgets", description="Add budget to a franchise (Admin only)")
async def add_budgets(ctx, franchise: str, amount: int):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    member = ctx.author
    
    if not is_admin(user_id, guild_id, member):
        await ctx.respond("❌ Only admins can add budgets!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    data["franchises"][franchise]["budget"] += amount
    save_data(data)
    
    await ctx.respond(f"✅ Added {amount} coins to {data['franchises'][franchise]['name']} (New budget: {data['franchises'][franchise]['budget']})")

@bot.slash_command(name="promote", description="Promote a player to Assistant Manager")
async def promote(ctx, player: discord.Member):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(str(player.id), guild_id)
    
    member = ctx.author
    if not is_manager(user_id, guild_id, member) and not is_admin(user_id, guild_id, member):
        await ctx.respond("❌ Only admins and managers can promote players!")
        return
    
    if player_key not in data["players"]:
        await ctx.respond("❌ Player not found!")
        return
    
    if data["players"][player_key]["franchise"] == "":
        await ctx.respond("❌ Player is not on any team!")
        return
    
    franchise_id = data["players"][player_key]["franchise"]
    if not can_manage_franchise(user_id, guild_id, franchise_id, member):
        await ctx.respond("❌ You don't have permission to manage this team!")
        return
    
    if player_key in data["franchises"][franchise_id]["assistant_managers"]:
        await ctx.respond("❌ Player is already an Assistant Manager!")
        return
    
    data["franchises"][franchise_id]["assistant_managers"].append(player_key)
    data["players"][player_key]["role"] = "Assistant Manager"
    save_data(data)
    
    await ctx.respond(f"⬆️ **{data['players'][player_key]['name']} has been promoted to Assistant Manager of {data['franchises'][franchise_id]['name']}!**")

@bot.slash_command(name="demote", description="Demote an Assistant Manager to Player")
async def demote(ctx, player: discord.Member):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(str(player.id), guild_id)
    
    member = ctx.author
    if not is_manager(user_id, guild_id, member) and not is_admin(user_id, guild_id, member):
        await ctx.respond("❌ Only admins and managers can demote players!")
        return
    
    if player_key not in data["players"]:
        await ctx.respond("❌ Player not found!")
        return
    
    if data["players"][player_key]["franchise"] == "":
        await ctx.respond("❌ Player is not on any team!")
        return
    
    franchise_id = data["players"][player_key]["franchise"]
    if not can_manage_franchise(user_id, guild_id, franchise_id, member):
        await ctx.respond("❌ You don't have permission to manage this team!")
        return
    
    if player_key not in data["franchises"][franchise_id]["assistant_managers"]:
        await ctx.respond("❌ Player is not an Assistant Manager!")
        return
    
    data["franchises"][franchise_id]["assistant_managers"].remove(player_key)
    data["players"][player_key]["role"] = "Player"
    save_data(data)
    
    await ctx.respond(f"⬇️ **{data['players'][player_key]['name']} has been demoted to Player on {data['franchises'][franchise_id]['name']}!**")

@bot.slash_command(name="lfp", description="Toggle Looking For Players")
async def lfp(ctx, franchise: str):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    
    member = ctx.author
    if not can_manage_franchise(user_id, guild_id, franchise, member):
        await ctx.respond("❌ You don't have permission to manage this franchise!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    data["franchises"][franchise]["is_lfp"] = not data["franchises"][franchise]["is_lfp"]
    save_data(data)
    
    if data["franchises"][franchise]["is_lfp"]:
        await ctx.respond(f"✅ {data['franchises'][franchise]['name']} is now **Looking For Players**!")
    else:
        await ctx.respond(f"✅ {data['franchises'][franchise]['name']} is no longer Looking For Players.")

@bot.slash_command(name="appoint", description="Appoint a manager (Admin only)")
async def appoint(ctx, franchise: str, manager: discord.Member):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    manager_key = get_player_key(str(manager.id), guild_id)
    
    member = ctx.author
    if not is_admin(user_id, guild_id, member):
        await ctx.respond("❌ Only admins can appoint managers!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    if manager_key not in data["players"]:
        await ctx.respond("❌ Player not found!")
        return
    
    if data["players"][manager_key]["franchise"] != franchise:
        await ctx.respond("❌ Player is not on this franchise!")
        return
    
    if manager_key in data["franchises"][franchise]["managers"]:
        await ctx.respond("❌ Player is already a manager!")
        return
    
    data["franchises"][franchise]["managers"].append(manager_key)
    data["players"][manager_key]["role"] = "Manager"
    save_data(data)
    
    await ctx.respond(f"✅ {data['players'][manager_key]['name']} is now a manager of {data['franchises'][franchise]['name']}!")

@bot.slash_command(name="disband", description="Disband a franchise (Admin only)")
async def disband(ctx, franchise: str):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    
    member = ctx.author
    if not is_admin(user_id, guild_id, member):
        await ctx.respond("❌ Only admins can disband franchises!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    for player_key in data["franchises"][franchise]["players"]:
        if player_key in data["players"]:
            data["players"][player_key]["franchise"] = ""
    
    del data["franchises"][franchise]
    save_data(data)
    
    await ctx.respond("✅ Franchise disbanded successfully!")

@bot.slash_command(name="offer", description="Make a transfer offer")
async def offer(ctx, from_franchise: str, to_franchise: str, player: discord.Member, amount: int):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(str(player.id), guild_id)
    
    member = ctx.author
    if not can_manage_franchise(user_id, guild_id, from_franchise, member):
        await ctx.respond("❌ You don't have permission to make offers!")
        return
    
    if from_franchise not in data["franchises"] or to_franchise not in data["franchises"]:
        await ctx.respond("❌ One or both franchises not found!")
        return
    
    if player_key not in data["players"]:
        await ctx.respond("❌ Player not found!")
        return
    
    if data["players"][player_key]["franchise"] != from_franchise:
        await ctx.respond("❌ Player is not on your franchise!")
        return
    
    if amount > data["franchises"][from_franchise]["budget"]:
        await ctx.respond("❌ Not enough budget!")
        return
    
    offer_id = str(random.randint(100000, 999999))
    data["offers"][offer_id] = {
        "guild_id": guild_id,
        "from_franchise": from_franchise,
        "to_franchise": to_franchise,
        "player_id": player_key,
        "amount": amount,
        "status": "pending"
    }
    save_data(data)
    
    await ctx.respond(f"✅ Offer #{offer_id} sent to {data['franchises'][to_franchise]['name']} for {data['players'][player_key]['name']} ({amount} coins)")

@bot.slash_command(name="release", description="Release a player")
async def release(ctx, player: discord.Member):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player_key = get_player_key(str(player.id), guild_id)
    
    member = ctx.author
    if player_key not in data["players"]:
        await ctx.respond("❌ Player not found!")
        return
    
    franchise_id = data["players"][player_key]["franchise"]
    if franchise_id == "":
        await ctx.respond("❌ Player is not on any franchise!")
        return
    
    if not can_manage_franchise(user_id, guild_id, franchise_id, member):
        await ctx.respond("❌ You don't have permission to release this player!")
        return
    
    data["franchises"][franchise_id]["players"].remove(player_key)
    data["players"][player_key]["franchise"] = ""
    save_data(data)
    
    await ctx.respond(f"✅ {data['players'][player_key]['name']} has been released from {data['franchises'][franchise_id]['name']}")

@bot.slash_command(name="roster_swap", description="Swap roles between two players")
async def roster_swap(ctx, franchise: str, player1: discord.Member, player2: discord.Member):
    guild_id = str(ctx.guild.id)
    user_id = str(ctx.author.id)
    player1_key = get_player_key(str(player1.id), guild_id)
    player2_key = get_player_key(str(player2.id), guild_id)
    
    member = ctx.author
    if not can_manage_franchise(user_id, guild_id, franchise, member):
        await ctx.respond("❌ You don't have permission to manage this franchise!")
        return
    
    if franchise not in data["franchises"]:
        await ctx.respond("❌ Franchise not found!")
        return
    
    if player1_key not in data["players"] or player2_key not in data["players"]:
        await ctx.respond("❌ One or both players not found!")
        return
    
    temp_role = data["players"][player1_key]["role"]
    data["players"][player1_key]["role"] = data["players"][player2_key]["role"]
    data["players"][player2_key]["role"] = temp_role
    save_data(data)
    
    await ctx.respond(f"✅ Swapped roles between {data['players'][player1_key]['name']} and {data['players'][player2_key]['name']}!")

# ============================================================
# RUN THE BOT
# ============================================================

if __name__ == "__main__":
    try:
        bot.run(TOKEN)
    except Exception as e:
        print(f"❌ Error: {e}")
