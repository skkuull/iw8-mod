local api = require("api")

if not api.InFrontend() then
	return
end

require("ServerBrowserRow")
require("ServerBrowserDetails")
require("ServerBrowserMenu")
require("PlayMenuButton")
