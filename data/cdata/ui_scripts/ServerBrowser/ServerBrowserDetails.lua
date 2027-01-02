local api = require("api")
local servers = require("servers")

local function AddText(parent, id, left, right, top, height)
	local text = LUI.UIStyledText.new()
	text.id = id
	text:SetRGBFromTable(SWATCHES.genericMenu.featuredHeader, 0)
	text:SetFont(FONTS.GetFont(FONTS.BodyRegular.File))
	text:SetAlignment(LUI.Alignment.Left)
	text:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * left, _1080p * right, _1080p * top, _1080p * (top + height))
	parent:addElement(text)
	parent[id] = text
	return text
end

local function AddField(parent, id, title, left, right, top)
	local label = AddText(parent, id .. "Title", left, right, top, 18)
	label:SetRGBFromTable(SWATCHES.genericButton.description, 0)
	label:setText(title, 0)
	return AddText(parent, id, left, right, top + 22, 22)
end

local function AddButton(parent, id, title, top, controllerIndex, action)
	local button = MenuBuilder.BuildRegisteredType("GenericButton", { controllerIndex = controllerIndex })
	button.id = id
	button.Text:setText(title, 0)
	button:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 588, _1080p * top, _1080p * (top + 42))
	button:addEventHandler("button_action", action)
	parent:addElement(button)
	parent[id] = button
end

local function SetText(text, value)
	if text.shownValue ~= value then
		text.shownValue = value
		text:setText(value, 0)
	end
end

local function SetMapImage(image, mapName)
	if image.shownMap ~= mapName then
		image.shownMap = mapName
		image:setImage(RegisterMaterial(api.GetMapImage(mapName)), 0)
	end
end

local function GetText(source, controllerIndex, fallback)
	local value = source:GetValue(controllerIndex)
	if value == nil or value == "" then
		return fallback
	end

	return value
end

local function GetModText(server, controllerIndex)
	local mod = GetText(server.mod, controllerIndex, "None")
	local state = GetText(server.modState, controllerIndex, "")
	if state == "" then
		return mod
	end

	return mod .. " (" .. state .. "^7)"
end

MenuBuilder.registerType("DedicatedServerBrowserDetails", function(_, controller)
	local controllerIndex = controller.controllerIndex
	local selection = controller.selection

	local self = LUI.UIElement.new()
	self.id = "DedicatedServerBrowserDetails"

	self.Info = LUI.UIElement.new()
	self.Info.id = "Info"
	self.Info:SetAnchorsAndPosition(0, 0, 0, 0, 0, 0, 0, 0)
	self:addElement(self.Info)

	self.Info.Background = LUI.UIImage.new()
	self.Info.Background.id = "Background"
	self.Info.Background:SetRGBFromInt(0, 0)
	self.Info.Background:SetAlpha(0.35, 0)
	self.Info.Background:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 588, 0, _1080p * 610)
	self.Info:addElement(self.Info.Background)

	local host = AddText(self.Info, "Host", 16, 572, 14, 32)
	host:SetAutoScrollStyle(LUI.UIStyledText.AutoScrollStyle.ScrollH)
	host:SetMaxVisibleLines(1)

	self.Info.MapImage = LUI.UIImage.new()
	self.Info.MapImage.id = "MapImage"
	self.Info.MapImage:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 588, _1080p * 60, _1080p * 372)
	self.Info:addElement(self.Info.MapImage)

	self.Info.Gradient = LUI.UIImage.new()
	self.Info.Gradient.id = "Gradient"
	self.Info.Gradient:SetRGBFromInt(0, 0)
	self.Info.Gradient:SetAlpha(0.85, 0)
	self.Info.Gradient:setImage(RegisterMaterial("widg_gradient_bottom_to_top"), 0)
	self.Info.Gradient:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 588, _1080p * 262, _1080p * 372)
	self.Info:addElement(self.Info.Gradient)

	AddText(self.Info, "Map", 16, 380, 302, 30)
	AddText(self.Info, "Type", 16, 380, 338, 22)
	AddText(self.Info, "Address", 380, 572, 340, 20):SetAlignment(LUI.Alignment.Right)

	AddField(self.Info, "Players", "PLAYERS", 16, 150, 390)
	AddField(self.Info, "Ping", "PING", 160, 250, 390)
	AddField(self.Info, "Private", "PRIVATE", 260, 360, 390)
	AddField(self.Info, "Mod", "MOD", 16, 290, 448)
	AddField(self.Info, "CustomMap", "CUSTOM MAP", 300, 572, 448)
	AddField(self.Info, "Description", "DESCRIPTION", 16, 572, 506):SetWordWrap(true)

	AddButton(self, "JoinButton", "JOIN SERVER", 622, controllerIndex, function()
		local server = servers.FindByAddress(selection.address, controllerIndex)
		if server ~= nil then
			api.JoinServer(controllerIndex, server.index)
		end
	end)

	AddButton(self, "RefreshButton", "REFRESH", 670, controllerIndex, controller.refresh)

	self.Update = function()
		local server = servers.FindByAddress(selection.address, controllerIndex)
		self.Info:SetAlpha(server and 1 or 0, 0)
		if server == nil then
			return
		end

		local info = self.Info
		SetText(info.Host, GetText(server.host, controllerIndex, "Unnamed server"))
		SetMapImage(info.MapImage, GetText(server.mapName, controllerIndex, ""))
		SetText(info.Map, GetText(server.map, controllerIndex, "Unknown map"))
		SetText(info.Type, api.GetGameTypeName(GetText(server.type, controllerIndex, "")))
		SetText(info.Address, GetText(server.address, controllerIndex, ""))
		SetText(info.Players, GetText(server.players, controllerIndex, ""))
		SetText(info.Ping, GetText(server.ping, controllerIndex, ""))
		SetText(info.Private, GetText(server.priv, controllerIndex, "No"))
		SetText(info.Mod, GetModText(server, controllerIndex))
		SetText(info.CustomMap, GetText(server.mapState, controllerIndex, "No"))
		SetText(info.Description, GetText(server.description, controllerIndex, "No description"))
	end

	return self
end)
