local function OpenMods(_, event)
	LUI.FlowManager.RequestAddMenu("ModSelectMenu", false, event.controller, false, {}, true)
	return true
end

local function AddModsButton(menu, controllerIndex)
	local button = MenuBuilder.BuildRegisteredType("FeaturedAccordionButton", { controllerIndex = controllerIndex })
	button.id = "ModsButton"
	button.Background.BackgroundImage:setImage(RegisterMaterial("button_private"), 0)
	button.Text:setText("MODS", 0)
	button.Description:setText("Load or unload a mod", 0)
	button:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 430, 0, _1080p * 50)
	button:addEventHandler("button_action", OpenMods)
	menu:addElement(button)
	menu.ModsButton = button
end

local buildButtons = MenuBuilder.m_types["mpplaymenubuttons"]
MenuBuilder.m_types["mpplaymenubuttons"] = function(menu, controller)
	local self = buildButtons(menu, controller)
	AddModsButton(self, controller and controller.controllerIndex or self:getRootController())
	return self
end
