local api = require("api")

return {
	{ id = "Host", title = "SERVER NAME", field = "host", left = 15, right = 395, alignment = LUI.Alignment.Left },
	{ id = "Players", title = "PLAYERS", field = "players", left = 405, right = 535, alignment = LUI.Alignment.Center },
	{ id = "Map", title = "MAP", field = "map", left = 550, right = 745, alignment = LUI.Alignment.Left },
	{ id = "Type", title = "GAME MODE", field = "type", left = 755, right = 935, alignment = LUI.Alignment.Left, format = api.GetGameTypeName },
	{ id = "Ping", title = "PING", field = "ping", left = 940, right = 1005, alignment = LUI.Alignment.Center },
	{ id = "Private", title = "PRIVATE", field = "priv", left = 1010, right = 1095, alignment = LUI.Alignment.Center }
}
