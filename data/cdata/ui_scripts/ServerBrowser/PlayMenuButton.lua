local title = "SERVER BROWSER"
local description = "Find and join dedicated servers"

local function BlockFocusOnFilter(button)
	local getNextFocusableElement = button.GetNextFocusableElement
	button.GetNextFocusableElement = function(self, direction, ...)
		if direction == "right" then
			return nil
		end

		return getNextFocusableElement(self, direction, ...)
	end
end

local function RemoveFilterPrompt(button)
	local addTooltipData = button.AddTooltipData
	button.AddTooltipData = function(self, controllerIndex, data, ...)
		data.promptsData = nil
		return addTooltipData(self, controllerIndex, data, ...)
	end
end

local function KeepDescription(button)
	local function SetDescription()
		button.Category:setText(description, 0)
	end

	local setupButton = button.SetupButton
	button.SetupButton = function(...)
		setupButton(...)
		SetDescription()
	end

	button:addEventHandler("enable", SetDescription)
	button.Description:setText(description, 0)
	SetDescription()
end

local function OpenServerBrowser(_, event)
	LUI.FlowManager.RequestAddMenu("DedicatedServerBrowser", false, event.controller, false, {}, true)
	return true
end

local buildContainer = MenuBuilder.m_types["quickplaybuttoncontainer"]
MenuBuilder.m_types["quickplaybuttoncontainer"] = function(menu, controller)
	local self = buildContainer(menu, controller)
	local button = self.QuickPlayButton

	button.NewItemNotification:RemoveFromParent()
	self.QuickPlayFilterButton:RemoveFromParent()
	button.Text:setText(title, 0)

	KeepDescription(button)
	RemoveFilterPrompt(button)
	BlockFocusOnFilter(button)
	button:registerEventHandler("button_action", OpenServerBrowser)
	return self
end

local buildButtons = MenuBuilder.m_types["mpplaymenubuttons"]
MenuBuilder.m_types["mpplaymenubuttons"] = function(menu, controller)
	local self = buildButtons(menu, controller)
	for _, id in ipairs({ "TournamentButton", "TrialEventButton", "PrivateMatchButton" }) do
		local button = self[id]
		if button and button.navigation then
			button.navigation.right = nil
		end
	end

	return self
end
