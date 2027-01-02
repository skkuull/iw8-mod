local api = require("api")
local servers = require("servers")
local columns = require("columns")

local refreshInterval = 250

local function CreateSelection()
	local selection = { rows = {} }

	selection.Select = function(address)
		selection.address = address
		for _, row in ipairs(selection.rows) do
			row.UpdateSelection()
		end
	end

	return selection
end

local function AddBackground(menu)
	local background = LUI.UIImage.new()
	background.id = "Background"
	background:SetRGBFromInt(0, 0)
	background:SetAlpha(0.6, 0)
	background:SetAnchorsAndPosition(0, 0, 0, 0, 0, 0, 0, 0)
	menu:addElement(background)
	ACTIONS.ScaleFullscreen(background)
end

local function AddHelperBar(menu, controllerIndex)
	menu.HelperBar = MenuBuilder.BuildRegisteredType("ButtonHelperBar", { controllerIndex = controllerIndex })
	menu.HelperBar.id = "HelperBar"
	menu.HelperBar:SetAnchorsAndPosition(0, 0, 1, 0, 0, 0, _1080p * -85, 0)
	menu.HelperBar:setPriority(10)
	menu:addElement(menu.HelperBar)

	local prompts = menu.HelperBar.ButtonHelperText
	prompts:PushButtonPrompt({ side = "left", button_ref = "button_secondary", priority = 10, helper_text = api.Localize("MENU/BACK") })
	prompts:PushButtonPrompt({ side = "left", button_ref = "button_primary", priority = -10, helper_text = api.Localize("LUA_MENU/SELECT") })
	prompts:PushButtonPrompt({ side = "left", button_ref = "button_alt1", priority = 5, helper_text = "Refresh" })
end

local function AddTitle(menu, controllerIndex)
	menu.MenuTitle = MenuBuilder.BuildRegisteredType("MenuTitle", { controllerIndex = controllerIndex })
	menu.MenuTitle.id = "MenuTitle"
	menu.MenuTitle.Line:SetLeft(0, 0)
	menu.MenuTitle:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 1020, 0, _1080p * 100)
	menu.MenuTitle:SetTitle("SERVER BROWSER")
	menu:addElement(menu.MenuTitle)
end

local function AddText(menu, id, left, right, top, height, alignment)
	local text = LUI.UIStyledText.new()
	text.id = id
	text:SetRGBFromTable(SWATCHES.genericButton.description, 0)
	text:SetFont(FONTS.GetFont(FONTS.BodyRegular.File))
	text:SetAlignment(alignment)
	text:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * left, _1080p * right, _1080p * top, _1080p * (top + height))
	menu:addElement(text)
	menu[id] = text
	return text
end

local function AddColumnTitles(menu)
	for _, column in ipairs(columns) do
		AddText(menu, column.id .. "Title", 96 + column.left, 96 + column.right, 178, 20, column.alignment):setText(column.title, 0)
	end
end

local function AddScrollbar(menu, controllerIndex)
	local scrollbar = MenuBuilder.BuildRegisteredType("VerticalMinimalScrollbar", { controllerIndex = controllerIndex })
	scrollbar.id = "Scrollbar"
	scrollbar:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * 1202, _1080p * 1214, _1080p * 206, _1080p * 858)
	menu:addElement(scrollbar)
	menu.Scrollbar = scrollbar

	menu.ServerList:AddScrollbar(LUI.UIScrollbar.new({
		direction = LUI.DIRECTION.vertical,
		eventListener = scrollbar,
		startCap = scrollbar.startCap,
		endCap = scrollbar.endCap,
		sliderArea = scrollbar.sliderArea,
		slider = scrollbar.sliderArea and scrollbar.sliderArea.slider,
		fixedSizeSlider = scrollbar.sliderArea and scrollbar.sliderArea.fixedSizeSlider
	}))
end

local function AddCounter(menu, controllerIndex)
	local arrows = MenuBuilder.BuildRegisteredType("GridCountArrows", { controllerIndex = controllerIndex })
	arrows.id = "GridCountArrows"
	arrows:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * 546, _1080p * 746, _1080p * 866, _1080p * 906)
	menu:addElement(arrows)
	menu.GridCountArrows = arrows

	menu.ServerList:AddArrow(arrows.ArrowUp)
	menu.ServerList:AddArrow(arrows.ArrowDown)
	menu.ServerList:AddItemNumbers(arrows.ListCount)
end

local function AddServerList(menu, controllerIndex, selection)
	menu.ServerList = LUI.UIDataSourceGrid.new({
		maxVisibleRows = 16,
		maxVisibleColumns = 1,
		scrollingThresholdX = 1,
		scrollingThresholdY = 1,
		buildArrowsLabel = false,
		wrapX = false,
		wrapY = false,
		maxVelocity = 5000,
		adjustSizeToContent = true,
		arrowsVerticalOffset = 0,
		springCoefficient = 400,
		controllerIndex = controllerIndex,
		buildChild = function()
			return MenuBuilder.BuildRegisteredType("DedicatedServerBrowserRow", {
				controllerIndex = controllerIndex,
				selection = selection
			})
		end,
		spacingX = _1080p * 4,
		spacingY = _1080p * 4,
		columnWidth = _1080p * 1100,
		rowHeight = _1080p * 37,
		horizontalAlignment = LUI.Alignment.Left,
		verticalAlignment = LUI.Alignment.Top
	})
	menu.ServerList.id = "ServerList"
	menu.ServerList:setUseStencil(true)
	menu.ServerList:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * 96, _1080p * 1196, _1080p * 206, _1080p * 858)
	menu:addElement(menu.ServerList)

	AddScrollbar(menu, controllerIndex)
	AddCounter(menu, controllerIndex)

	local dataSource = LUI.DataSourceFromList.new(servers.count)
	dataSource.MakeDataSourceAtIndex = function(_, index)
		return servers.Get(index)
	end

	menu.ServerList:SetGridDataSource(dataSource)
end

local function SetStatusText(text, value)
	if text.shownValue ~= value then
		text.shownValue = value
		text:setText(value, 0)
	end
end

local function Update(menu, controllerIndex, selection)
	api.CreateServersDataModels(controllerIndex)

	local count = servers.count:GetValue(controllerIndex) or 0
	local playerCount = servers.playerCount:GetValue(controllerIndex) or 0
	local isSearching = servers.searching:GetValue(controllerIndex) == 1

	if count > 0 and servers.FindByAddress(selection.address, controllerIndex) == nil then
		selection.Select(servers.Get(0).address:GetValue(controllerIndex))
	end

	SetStatusText(menu.Totals, "Players: " .. playerCount .. "   Servers: " .. count)
	SetStatusText(menu.EmptyText, count > 0 and "" or (isSearching and "Searching for servers..." or "No servers found"))
	menu.Details.Update()
end

local function StartUpdates(menu, controllerIndex, selection)
	menu:Wait(refreshInterval).onComplete = function()
		Update(menu, controllerIndex, selection)
		StartUpdates(menu, controllerIndex, selection)
	end
end

local function AddBindings(menu, controllerIndex, refresh)
	menu.bindButton = LUI.UIBindButton.new()
	menu.bindButton.id = "selfBindButton"
	menu:addElement(menu.bindButton)

	menu.bindButton:addEventHandler("button_secondary", function()
		ACTIONS.LeaveMenu(menu)
	end)

	menu.bindButton:addEventHandler("button_alt1", refresh)
end

MenuBuilder.registerType("DedicatedServerBrowser", function(_, controller)
	local controllerIndex = controller.controllerIndex
	local selection = CreateSelection()

	local self = LUI.UIElement.new()
	self.id = "DedicatedServerBrowser"

	local refresh = function()
		api.RefreshServerList(controllerIndex)
		Update(self, controllerIndex, selection)
	end

	AddBackground(self)
	AddHelperBar(self, controllerIndex)
	AddTitle(self, controllerIndex)
	AddColumnTitles(self)
	AddText(self, "Totals", 796, 1196, 140, 20, LUI.Alignment.Right)
	AddText(self, "EmptyText", 96, 1196, 400, 28, LUI.Alignment.Center)
	AddServerList(self, controllerIndex, selection)

	self.Details = MenuBuilder.BuildRegisteredType("DedicatedServerBrowserDetails", {
		controllerIndex = controllerIndex,
		selection = selection,
		refresh = refresh
	})
	self.Details.id = "Details"
	self.Details:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * 1236, _1080p * 1824, _1080p * 146, _1080p * 858)
	self:addElement(self.Details)

	self:addElement(MenuBuilder.BuildRegisteredType("FrontendCameraMover", { enableSway = false, controllerIndex = controllerIndex }))
	self:addElement(MP.GetGameModeMaterialStreamer())
	self:addElement(Lobby.GetMPMapMaterialStreamer())
	self:addElement(Lobby.GetMPMapPreloadStreamer(controllerIndex))

	AddBindings(self, controllerIndex, refresh)
	refresh()
	StartUpdates(self, controllerIndex, selection)
	return self
end)
