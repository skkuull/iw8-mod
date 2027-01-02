if not Engine.DDJFBBJAIG() then -- Engine.InFrontend
	return
end

local getDvarBool = Dvar.IBEGCHEFE
local setDvarBool = Dvar.DHEGHJJJHI
local getDvarInt = Dvar.CFHDGABACF
local execute = Engine.EBIDFIDHIE
local localize = Engine.CBBHFCGDIC

local maxLevel = 55
local maxOfficerRank = 100

local function GetLevel(controllerIndex)
	return math.min(OnlineProgression.BDHJABHDDC(controllerIndex) + 1, maxLevel) -- rank
end

local function GetOfficerRank(controllerIndex)
	local season = getDvarInt("LRTSSKLKPK") -- current_season
	if OnlineProgression.DFDGDCIAHI(controllerIndex, season) > 0 then -- season xp
		return math.min(OnlineProgression.CFEDCBACGI(controllerIndex, season) + 1, maxOfficerRank) -- season rank
	end

	return 0
end

local function Range(first, last)
	local labels = {}
	for value = first, last do
		table.insert(labels, value == 0 and "NONE" or tostring(value))
	end

	return labels
end

local rows = {
	{
		header = "UNLOCKS"
	},
	{
		id = "Items",
		title = "ITEMS",
		description = "Weapons, attachments, perks, equipment, killstreaks and field upgrades.",
		labels = { "LOCKED", "UNLOCKED" },
		get = function()
			return getDvarBool("cg_unlockall_items") and 2 or 1
		end,
		set = function(index)
			setDvarBool("cg_unlockall_items", index == 2)
		end
	},
	{
		id = "Loot",
		title = "LOOT",
		description = "Operators, skins, camos, charms, calling cards, emblems, sprays and other cosmetics.",
		labels = { "LOCKED", "UNLOCKED" },
		get = function()
			return getDvarBool("cg_unlockall_loot") and 2 or 1
		end,
		set = function(index)
			setDvarBool("cg_unlockall_loot", index == 2)
		end
	},
	{
		header = "PROGRESSION"
	},
	{
		id = "Level",
		title = "LEVEL",
		description = "Your military rank, from 1 to 55. Changing it resets your officer rank.",
		labels = Range(1, maxLevel),
		get = function(controllerIndex)
			return GetLevel(controllerIndex)
		end,
		set = function(index)
			execute("setrank " .. index)
		end
	},
	{
		id = "OfficerRank",
		title = "OFFICER RANK",
		description = "The seasonal ranks after level 55, from 1 to 100. Setting one puts you at level 55.",
		labels = Range(0, maxOfficerRank),
		get = function(controllerIndex)
			return GetOfficerRank(controllerIndex) + 1
		end,
		set = function(index)
			execute("setofficerrank " .. (index - 1))
		end
	}
}

local function AddText(parent, id, font, size, left, right, top, alignment)
	local text = LUI.UIStyledText.new()
	text.id = id
	text:SetRGBFromTable(SWATCHES.genericButton.description, 0)
	text:SetFont(FONTS.GetFont(font))
	text:SetAlignment(alignment or LUI.Alignment.Left)
	text:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * left, _1080p * right, _1080p * top, _1080p * (top + size))
	parent:addElement(text)
	parent[id] = text
	return text
end

local function AddHeader(list, controllerIndex, title)
	local header = MenuBuilder.BuildRegisteredType("GenericHeader", { controllerIndex = controllerIndex })
	header.Title:setText(title, 0)
	header:SetAnchorsAndPosition(0, 0, 0, 1, 0, 0, 0, _1080p * 35)
	list:addElement(header)
end

local function AddRow(menu, list, controllerIndex, row)
	local button = MenuBuilder.BuildRegisteredType("GenericArrowButton", { controllerIndex = controllerIndex })
	button.id = row.id
	button.Title:setText(row.title, 0)
	button:SetAnchorsAndPosition(0, 0, 0, 1, 0, 0, 0, _1080p * 40)
	list:addElement(button)
	list[row.id] = button

	LUI.AddUIArrowTextButtonLogic(button, controllerIndex, {
		wrapAround = false,
		labels = row.labels,
		defaultValue = row.get(controllerIndex),
		action = function(index)
			row.set(index)
		end
	})

	local function ShowDescription()
		menu.Description:setText(row.description, 0)
	end

	button:addEventHandler("gain_focus", ShowDescription)
	button:addEventHandler("button_over", ShowDescription)
end

local function AddSummary(menu, controllerIndex)
	AddText(menu, "SummaryTitle", FONTS.MainBold.File, 36, 1236, 1824, 216)
	AddText(menu, "SummaryText", FONTS.BodyRegular.File, 24, 1236, 1824, 262)
	AddText(menu, "Description", FONTS.BodyRegular.File, 24, 1236, 1824, 330)

	local function Update()
		local level = GetLevel(controllerIndex)
		local officerRank = GetOfficerRank(controllerIndex)
		menu.SummaryTitle:setText(officerRank > 0 and ("OFFICER RANK " .. officerRank) or ("LEVEL " .. level), 0)
		menu.SummaryText:setText("Level " .. (officerRank > 0 and maxLevel + officerRank or level) .. " of " .. (maxLevel + maxOfficerRank), 0)
	end

	local function Refresh()
		Update()
		menu:Wait(500).onComplete = Refresh
	end

	Refresh()
end

MenuBuilder.registerType("ModStatsMenu", function(_, controller)
	local controllerIndex = controller.controllerIndex

	local self = LUI.UIElement.new()
	self.id = "ModStatsMenu"

	local background = LUI.UIImage.new()
	background.id = "Background"
	background:SetRGBFromInt(0, 0)
	background:SetAlpha(0.6, 0)
	background:SetAnchorsAndPosition(0, 0, 0, 0, 0, 0, 0, 0)
	self:addElement(background)
	ACTIONS.ScaleFullscreen(background)

	local title = MenuBuilder.BuildRegisteredType("MenuTitle", { controllerIndex = controllerIndex })
	title.id = "MenuTitle"
	title.Line:SetLeft(0, 0)
	title:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 1020, 0, _1080p * 100)
	title:SetTitle("STATS")
	self:addElement(title)

	local list = LUI.UIVerticalList.new()
	list.id = "OptionList"
	list:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * 96, _1080p * 1016, _1080p * 216, _1080p * 816)
	list:SetSpacing(8 * _1080p)
	self:addElement(list)
	self.OptionList = list

	AddSummary(self, controllerIndex)
	for _, row in ipairs(rows) do
		if row.header then
			AddHeader(list, controllerIndex, row.header)
		else
			AddRow(self, list, controllerIndex, row)
		end
	end

	local helperBar = MenuBuilder.BuildRegisteredType("ButtonHelperBar", { controllerIndex = controllerIndex })
	helperBar.id = "HelperBar"
	helperBar:SetAnchorsAndPosition(0, 0, 1, 0, 0, 0, _1080p * -85, 0)
	helperBar:setPriority(10)
	self:addElement(helperBar)
	helperBar.ButtonHelperText:PushButtonPrompt({ side = "left", button_ref = "button_secondary", priority = 10, helper_text = localize("MENU/BACK") })

	self.bindButton = LUI.UIBindButton.new()
	self.bindButton.id = "selfBindButton"
	self:addElement(self.bindButton)
	self.bindButton:addEventHandler("button_secondary", function()
		ACTIONS.LeaveMenu(self)
	end)

	self:addElement(MenuBuilder.BuildRegisteredType("FrontendCameraMover", { enableSway = false, controllerIndex = controllerIndex }))
	return self
end)

-- add a STATS button under the stats section of the barracks menu
local buildBarracksButtons = MenuBuilder.m_types["mpbarracksmenubuttons"]
MenuBuilder.m_types["mpbarracksmenubuttons"] = function(menu, controller)
	local self = buildBarracksButtons(menu, controller)
	local controllerIndex = type(controller) == "table" and controller.controllerIndex or controller
	if not controllerIndex then
		controllerIndex = self:getRootController()
	end

	local button = MenuBuilder.BuildRegisteredType("PlayMenuButton", { controllerIndex = controllerIndex })
	button.id = "ModStatsButton"
	button.Text:setText("UNLOCKS & RANK", 0)
	button.Description:setText("Unlock every item and cosmetic, and set your level and officer rank.", 0)
	button:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 430, _1080p * 540, _1080p * 590)
	button:addEventHandler("button_action", function(_, event)
		LUI.FlowManager.RequestAddMenu("ModStatsMenu", false, event.controller, false, {}, true)
	end)

	self:addElement(button)
	self.ModStatsButton = button
	return self
end
