local widgets = require("widgets")

local updateInterval = 100
local barLeft = 660
local barRight = 1260

local function GetProgressText(fraction)
	return fraction >= 0 and math.floor(fraction * 100) .. "%" or ""
end

local function SetProgress(menu, fraction)
	local right = barLeft + (barRight - barLeft) * math.max(fraction, 0)
	menu.Bar:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * barLeft, _1080p * right, _1080p * 560, _1080p * 572)
	widgets.SetText(menu.Progress, GetProgressText(fraction))
end

local function Close(menu)
	if not menu.isClosing then
		menu.isClosing = true
		ACTIONS.LeaveMenu(menu)
	end
end

local function Update(menu)
	local isActive, isError, text, fraction = download.getstatus()
	if not isActive then
		Close(menu)
		return
	end

	menu.BarBackground:SetAlpha(isError and 0 or 1, 0)
	menu.Bar:SetAlpha(isError and 0 or 1, 0)
	SetProgress(menu, fraction)

	widgets.SetText(menu.Title, isError and "CONNECTION FAILED" or "JOINING SERVER")
	widgets.SetText(menu.Status, text)
	widgets.SetText(menu.CancelButton.Text, isError and "OK" or "CANCEL")
end

local function StartUpdates(menu)
	menu:Wait(updateInterval).onComplete = function()
		Update(menu)
		if not menu.isClosing then
			StartUpdates(menu)
		end
	end
end

MenuBuilder.registerType("ModDownloadPopup", function(_, controller)
	local controllerIndex = controller.controllerIndex

	local self = LUI.UIVerticalNavigator.new()
	self.id = "ModDownloadPopup"

	local cancel = function()
		download.abort()
		Close(self)
	end

	widgets.AddFullscreenImage(self, "Darkener", 0.7)
	widgets.AddImage(self, "Background", 0.9, 620, 1300, 390, 680)
	widgets.AddText(self, "Title", 660, 1260, 415, 32)
	widgets.AddText(self, "Status", 660, 1260, 465, 20):SetWordWrap(true)
	widgets.AddImage(self, "BarBackground", 1, barLeft, barRight, 560, 572):SetRGBFromInt(0x303030, 0)
	widgets.AddImage(self, "Bar", 1, barLeft, barLeft, 560, 572):SetRGBFromTable(SWATCHES.Global.keyColor, 0)
	widgets.AddText(self, "Progress", 660, 1260, 580, 20)
	widgets.AddButton(self, "CancelButton", "CANCEL", 660, 1260, 620, controllerIndex, cancel)
	widgets.AddBackBinding(self, cancel)

	Update(self)
	StartUpdates(self)
	return self
end)
