local api = {
	InFrontend = Engine.DDJFBBJAIG,
	Localize = Engine.CBBHFCGDIC,
	TableLookup = StringTable.DIFCHIGDFB,
	RefreshServerList = Lobby.JIFFFICJH,
	CreateServersDataModels = Lobby.CBHADHEHAH,
	JoinServer = Lobby.CCIAIGDIIC,
	GetMapImageByName = Lobby.EBFJDJEJJE
}

function api.GetGameTypeName(gameType)
	local types = CSV.gameTypesTable
	local name = api.TableLookup(types.file, types.cols.ref, gameType, types.cols.name)
	if name == nil or name == "" then
		return gameType
	end

	return api.Localize(name)
end

function api.GetMapImage(mapName)
	local image = api.GetMapImageByName(mapName)
	if image == nil or image == "" then
		return Lobby.DefaultMapImage
	end

	return image
end

return api
