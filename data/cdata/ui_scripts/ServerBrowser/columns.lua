local api = require("api")

return {
	{ id = "Host", title = "SERVER NAME", field = "host", left = 15, right = 340, alignment = LUI.Alignment.Left },
	{ id = "Players", title = "PLAYERS", field = "players", left = 350, right = 450, alignment = LUI.Alignment.Center },
	{ id = "Map", title = "MAP", field = "map", left = 460, right = 645, alignment = LUI.Alignment.Left },
	{ id = "Type", title = "GAME MODE", field = "type", left = 655, right = 800, alignment = LUI.Alignment.Left, format = api.GetGameTypeName },
	{ id = "Mod", title = "MOD", field = "mod", left = 810, right = 930, alignment = LUI.Alignment.Left },
	{ id = "Ping", title = "PING", field = "ping", left = 940, right = 1005, alignment = LUI.Alignment.Center },
	{ id = "Private", title = "PRIVATE", field = "priv", left = 1010, right = 1095, alignment = LUI.Alignment.Center }
}
