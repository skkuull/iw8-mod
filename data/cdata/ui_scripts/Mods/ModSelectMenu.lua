local widgets = require("widgets")

local modsPerPage = 13
local firstRowTop = 160
local rowHeight = 50

local function GetEntries()
	local entries = { { mod = "", title = "No mod" } }
	for _, mod in ipairs(mods.getlist()) do
		entries[#entries + 1] = { mod = mod, title = (mod:gsub("^mods/", "")) }
	end

	return entries
end

local function GetDescription(entry)
	if entry.mod == "" then
		return "Play the game without a mod."
	end

	local description = mods.getdescription(entry.mod)
	return description ~= "" and description or "No description"
end

local function AddHelperBar(menu, controllerIndex)
	menu.HelperBar = MenuBuilder.BuildRegisteredType("ButtonHelperBar", { controllerIndex = controllerIndex })
	menu.HelperBar.id = "HelperBar"
	menu.HelperBar:SetAnchorsAndPosition(0, 0, 1, 0, 0, 0, _1080p * -85, 0)
	menu.HelperBar:setPriority(10)
	menu:addElement(menu.HelperBar)

	local prompts = menu.HelperBar.ButtonHelperText
	prompts:PushButtonPrompt({ side = "left", button_ref = "button_secondary", priority = 10, helper_text = Engine.CBBHFCGDIC("MENU/BACK") })
	prompts:PushButtonPrompt({ side = "left", button_ref = "button_primary", priority = -10, helper_text = Engine.CBBHFCGDIC("LUA_MENU/SELECT") })
end

local function AddTitle(menu, controllerIndex)
	menu.MenuTitle = MenuBuilder.BuildRegisteredType("MenuTitle", { controllerIndex = controllerIndex })
	menu.MenuTitle.id = "MenuTitle"
	menu.MenuTitle.Line:SetLeft(0, 0)
	menu.MenuTitle:SetAnchorsAndPosition(0, 1, 0, 1, 0, _1080p * 1020, 0, _1080p * 100)
	menu.MenuTitle:SetTitle("MODS")
	menu:addElement(menu.MenuTitle)
end

local function AddModButton(menu, entry, row, controllerIndex)
	local isLoaded = entry.mod:lower() == mods.getcurrent():lower()
	local title = isLoaded and entry.title .. " ^2(loaded)" or entry.title
	local top = firstRowTop + (row - 1) * rowHeight

	local button = widgets.AddButton(menu, "Mod" .. row, title, 96, 796, top, controllerIndex, function()
		if not isLoaded then
			mods.load(entry.mod)
		end
	end)

	button:addEventHandler("button_over", function()
		widgets.SetText(menu.ModName, entry.title)
		widgets.SetText(menu.ModDescription, GetDescription(entry))
	end)
end

local function AddModButtons(menu, entries, page, controllerIndex)
	local first = (page - 1) * modsPerPage
	local pageCount = math.ceil(#entries / modsPerPage)
	local row = 1

	while row <= modsPerPage and entries[first + row] do
		AddModButton(menu, entries[first + row], row, controllerIndex)
		row = row + 1
	end

	if pageCount > 1 then
		local title = "NEXT PAGE (" .. page .. "/" .. pageCount .. ")"
		widgets.AddButton(menu, "NextPage", title, 96, 796, firstRowTop + modsPerPage * rowHeight, controllerIndex, function()
			LUI.FlowManager.RequestAddMenu("ModSelectMenu", false, controllerIndex, true, { page = page % pageCount + 1 }, true)
		end)
	end
end

MenuBuilder.registerType("ModSelectMenu", function(_, controller)
	local controllerIndex = controller.controllerIndex

	local self = LUI.UIVerticalNavigator.new()
	self.id = "ModSelectMenu"

	widgets.AddFullscreenImage(self, "Background", 0.6)
	AddHelperBar(self, controllerIndex)
	AddTitle(self, controllerIndex)

	widgets.AddImage(self, "DetailsBackground", 0.35, 836, 1824, firstRowTop, 800)
	widgets.AddText(self, "ModName", 860, 1800, firstRowTop + 20, 32)
	widgets.AddText(self, "ModDescription", 860, 1800, firstRowTop + 70, 22):SetWordWrap(true)

	AddModButtons(self, GetEntries(), controller.page or 1, controllerIndex)

	self:addElement(MenuBuilder.BuildRegisteredType("FrontendCameraMover", { enableSway = false, controllerIndex = controllerIndex }))

	widgets.AddBackBinding(self, function()
		ACTIONS.LeaveMenu(self)
	end)

	return self
end)
