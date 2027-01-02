local root = "frontEnd.systemLinkMenu.serverBrowser"
local fields = {
	"host", "map", "mapName", "players", "type", "mod", "modState", "mapState", "ping", "priv", "address", "description"
}

local servers = {
	count = LUI.DataSourceInGlobalModel.new(root .. ".serverCount"),
	playerCount = LUI.DataSourceInGlobalModel.new(root .. ".playerCount"),
	searching = LUI.DataSourceInGlobalModel.new(root .. ".searching"),
	entries = {}
}

function servers.Get(index)
	if servers.entries[index] == nil then
		local entry = { index = index }
		for _, field in ipairs(fields) do
			entry[field] = LUI.DataSourceInGlobalModel.new(root .. "." .. index .. "." .. field)
		end

		servers.entries[index] = entry
	end

	return servers.entries[index]
end

function servers.FindByAddress(address, controllerIndex)
	local count = servers.count:GetValue(controllerIndex) or 0
	for index = 0, count - 1 do
		local entry = servers.Get(index)
		if entry.address:GetValue(controllerIndex) == address then
			return entry
		end
	end

	return nil
end

return servers
