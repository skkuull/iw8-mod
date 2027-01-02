local widgets = {}

widgets.AddImage = function(parent, id, alpha, left, right, top, bottom)
	local image = LUI.UIImage.new()
	image.id = id
	image:SetRGBFromInt(0, 0)
	image:SetAlpha(alpha, 0)
	image:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * left, _1080p * right, _1080p * top, _1080p * bottom)
	parent:addElement(image)
	parent[id] = image
	return image
end

widgets.AddFullscreenImage = function(parent, id, alpha)
	local image = LUI.UIImage.new()
	image.id = id
	image:SetRGBFromInt(0, 0)
	image:SetAlpha(alpha, 0)
	image:SetAnchorsAndPosition(0, 0, 0, 0, 0, 0, 0, 0)
	parent:addElement(image)
	ACTIONS.ScaleFullscreen(image)
end

widgets.AddText = function(parent, id, left, right, top, height)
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

widgets.AddButton = function(parent, id, title, left, right, top, controllerIndex, action)
	local button = MenuBuilder.BuildRegisteredType("GenericButton", { controllerIndex = controllerIndex })
	button.id = id
	button.Text:setText(title, 0)
	button:SetAnchorsAndPosition(0, 1, 0, 1, _1080p * left, _1080p * right, _1080p * top, _1080p * (top + 42))
	button:addEventHandler("button_action", action)
	parent:addElement(button)
	parent[id] = button
	return button
end

widgets.SetText = function(text, value)
	if text.shownValue ~= value then
		text.shownValue = value
		text:setText(value, 0)
	end
end

widgets.AddBackBinding = function(menu, action)
	menu.bindButton = LUI.UIBindButton.new()
	menu.bindButton.id = "selfBindButton"
	menu:addElement(menu.bindButton)
	menu.bindButton:addEventHandler("button_secondary", action)
end

return widgets
