local api = require("api")
local columns = require("columns")

local function UpdateColors(row)
	local color = SWATCHES.genericMenu.featuredHeader
	if row.isOver or row.isSelected then
		color = SWATCHES.Global.keyColor
	end

	row.Background:SetAlpha(row.isOver and 0.9 or (row.isSelected and 0.7 or 0.35), 0)
	row.SelectedLine:SetAlpha(row.isSelected and 1 or 0, 0)

	for _, column in ipairs(columns) do
		row[column.id]:SetRGBFromTable(color, 0)
	end
end

local function GetAddress(row, controllerIndex)
	local server = row:GetDataSource()
	return server and server.address:GetValue(controllerIndex)
end

local function AddColumn(row, column, controllerIndex)
	local text = LUI.UIStyledText.new()
	text.id = column.id
	text:SetFont(FONTS.GetFont(FONTS.BodyRegular.File))
	text:SetAlignment(column.alignment)
	text:SetAutoScrollStyle(LUI.UIStyledText.AutoScrollStyle.ScrollH)
	text:SetStartupDelay(1000)
	text:SetLineHoldTime(400)
	text:SetAnimMoveTime(150)
	text:SetAnimMoveSpeed(50)
	text:SetEndDelay(1000)
	text:SetCrossfadeTime(400)
	text:SetFadeInTime(300)
	text:SetFadeOutTime(300)
	text:SetMaxVisibleLines(1)
	text:SetAnchorsAndPosition(0, 1, 0.5, 0.5, _1080p * column.left, _1080p * column.right, _1080p * -11, _1080p * 11)
	text:SubscribeToModelThroughElement(row, column.field, function()
		local value = row:GetDataSource()[column.field]:GetValue(controllerIndex)
		if value ~= nil then
			text:setText(column.format and column.format(value) or value, 0)
		end
	end)

	row:addElement(text)
	row[column.id] = text
end

MenuBuilder.registerType("DedicatedServerBrowserRow", function(_, controller)
	local controllerIndex = controller.controllerIndex
	local selection = controller.selection

	local self = LUI.UIButton.new()
	self.id = "DedicatedServerBrowserRow"
	self:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 1100, 0, _1080p * 37)

	self.Background = LUI.UIImage.new()
	self.Background.id = "Background"
	self.Background:SetRGBFromInt(0, 0)
	self:addElement(self.Background)

	self.SelectedLine = LUI.UIImage.new()
	self.SelectedLine.id = "SelectedLine"
	self.SelectedLine:SetRGBFromTable(SWATCHES.Global.keyColor, 0)
	self.SelectedLine:SetAnchorsAndPosition(0, 1, 0, 0, 0, _1080p * 4, 0, 0)
	self:addElement(self.SelectedLine)

	for _, column in ipairs(columns) do
		AddColumn(self, column, controllerIndex)
	end

	self.UpdateSelection = function()
		local address = GetAddress(self, controllerIndex)
		self.isSelected = address ~= nil and address == selection.address
		UpdateColors(self)
	end

	self:SubscribeToModelThroughElement(self, "address", self.UpdateSelection)

	self:addEventHandler("button_over", function()
		self.isOver = true
		if LUI.IsLastInputMouseNavigation(controllerIndex) then
			UpdateColors(self)
		else
			selection.Select(GetAddress(self, controllerIndex))
		end
	end)

	self:addEventHandler("button_up", function()
		self.isOver = false
		UpdateColors(self)
	end)

	self:addEventHandler("button_action", function()
		local address = GetAddress(self, controllerIndex)
		if address ~= nil and address == selection.address then
			api.JoinServer(controllerIndex, self:GetDataSource().index)
		else
			selection.Select(address)
		end
	end)

	UpdateColors(self)
	table.insert(selection.rows, self)
	return self
end)
