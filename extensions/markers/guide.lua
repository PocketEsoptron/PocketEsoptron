-- A tapped marker's guide next to it: the picture and text, appsample's
-- comments one at a time, < > through the markers on that spot, and
-- "Mark as collected".

local catalog = require("catalog")
local collected = require("collected")

local guide = {}

local shown_routes = {}
guide.shown_routes = shown_routes

-- the open one: { stack = { points }, at, point, map }, nil when closed
guide.open = nil
local commentAt = 1
-- where it was drawn last frame, a tap there isn't for the markers under it
local rect

local GAP = 10
-- how far the map can move under the open guide before it closes, past
-- what a zoom moves it, and the zoom change that starts the count again
local MOVE_CLOSES = 8
local ZOOM_RESTARTS = 0.02
-- a tapped picture shown over the whole map, until the next tap
local bigPicture

-- the one the open guide last followed onto
local followed

function guide.close()
    guide.open, rect, bigPicture, followed = nil, nil, nil, nil
end

function guide.covers(x, y)
    return rect and x and x >= rect[1] and x <= rect[3] and y >= rect[2] and y <= rect[4]
end

-- the one < or > asked for, shown once the frame's guide is drawn
local nextAt = nil

local function show(at)
    local count = #guide.open.stack
    at = (at - 1) % count + 1
    guide.open.at, guide.open.point = at, guide.open.stack[at]
    commentAt = 1
end

-- the open guide followed onto this one last
function guide.following(id)
    return followed == id
end

local function indexIn(stack, id)
    for i, point in ipairs(stack) do
        if point.id == id then return i end
    end
end

-- opens on stack[1] with the ones on its spot, or shows it if the open guide has it
function guide.follow(stack, mapId)
    local id = stack[1].id
    if followed == id then return end
    followed = id
    local at = guide.open and indexIn(guide.open.stack, id)
    if at then
        if at ~= guide.open.at then show(at) end
        return
    end
    guide.open = { stack = stack, map = mapId }
    show(1)
    if PermissionState("network") == "not_asked" then AskForPermission("network") end
end

-- the same spot tapped again closes it
function guide.tap(stack, mapId)
    if guide.open and followed == stack[1].id then
        guide.close()
        return
    end
    followed = nil
    guide.follow(stack, mapId)
end

-- sizes are for 100%, k is the guide size picked
local k = 1
local function px(n) return n * k end

local theme

local GREEN, GREEN_HOVER = 0x3F9E5AFF, 0x52B96FFF

-- the controller drives the map: buttons show the keys that press them
local padOn = false

-- the keys for pad as tall as text of size
local function keysHeight(size) return size * 1.15 end

-- how wide a button with the controller's keys has to be
local function keysButtonWidth(pad, size)
    return math.max(px(44), PadKeysSize(pad, keysHeight(size)) + px(20))
end

-- how: active (green), primary (the accent), pad (the controller key or
-- combo that presses it too, shown on it with the controller), keysOnly (the
-- keys in place of the label)
local function button(x0, y0, x1, y1, label, size, how)
    how = how or {}
    local clicked, hovered = ClickArea(x0, y0, x1, y1, how.pad and { pad = how.pad } or nil)
    local fill, ink = hovered and theme.picked or theme.button, theme.text
    if how.active then fill = hovered and GREEN_HOVER or GREEN end
    if how.primary then fill, ink = theme.accent, theme.onAccent end
    DrawRect(x0, y0, x1, y1, fill, { rounding = (y1 - y0) / 2 })
    local w, h = TextSize(label, size)
    local keys, kh = 0, keysHeight(size)
    if padOn and how.pad then keys = PadKeysSize(how.pad, kh) end
    if keys > 0 and how.keysOnly then
        DrawPadKeys(how.pad, (x0 + x1 - keys) / 2, (y0 + y1 - kh) / 2, kh)
    elseif keys > 0 then
        local gap = px(8)
        local left = (x0 + x1 - keys - gap - w) / 2
        DrawPadKeys(how.pad, left, (y0 + y1 - kh) / 2, kh)
        DrawText(label, left + keys + gap, (y0 + y1 - h) / 2, size, ink)
    else
        DrawText(label, (x0 + x1 - w) / 2, (y0 + y1 - h) / 2, size, ink)
    end
    return clicked
end

-- a pair of < > buttons at the row's end, the controller's keys on them
-- when it drives the map; gives the row's height. Each is called when tapped.
local function arrows(xEnd, y, size, pads, onBack, onNext)
    local h = padOn and px(32) or px(26)
    local backW = padOn and keysButtonWidth(pads[1], size) or px(32)
    local nextW = padOn and keysButtonWidth(pads[2], size) or px(32)
    local nextX = xEnd - nextW
    local backX = nextX - px(6) - backW
    if button(backX, y, backX + backW, y + h, "<", size, { pad = pads[1], keysOnly = true }) then onBack() end
    if button(nextX, y, xEnd, y + h, ">", size, { pad = pads[2], keysOnly = true }) then onNext() end
    return h, xEnd - backX
end

-- a key and what it does, as a line of the card; gives its height
local function keyLine(pad, words, x, y, size, draw)
    if not padOn then return 0 end
    local kh = keysHeight(size)
    if draw then
        DrawPadKeys(pad, x, y, kh)
        local _, h = TextSize(words, size)
        DrawText(words, x + PadKeysSize(pad, kh) + px(8), y + (kh - h) / 2, size, theme.muted)
    end
    return kh + px(8)
end

-- text in lines that fit width, gives back how tall it is
local function textBlock(text, x, y, size, color, width, draw)
    local _, h = TextSize(text, size, { wrap = width })
    if draw then DrawText(text, x, y, size, color, { wrap = width }) end
    return h
end

-- a picture fit into width and at most maxHeight tall, nothing until it's loaded
local function picture(url, width, maxHeight)
    if not url or url == "" or maxHeight <= 0 then return nil end
    local image, w, h = GetWebImage(url)
    if not image or not w or w == 0 then return nil end
    local scale = math.min(width / w, maxHeight / h)
    return image, w * scale, h * scale
end

-- big: View shows this one big, while none is
local function drawPicture(image, url, x, y, w, h, big)
    DrawImage(image, x, y, x + w, y + h)
    if ClickArea(x, y, x + w, y + h, big and not bigPicture and { pad = "View" } or nil) then bigPicture = url end
end

-- the tapped picture as big as the map lets it, a tap anywhere closes it
local function drawBig(view, right, wasBigPicture)
    local width, height = right - view.left - GAP * 4, view.bottom - view.top - GAP * 4
    local image, w, h = GetWebImage(bigPicture, { full = true })
    -- the small one while the full one downloads
    if not image then image, w, h = GetWebImage(bigPicture) end
    if not image or not w or w == 0 then
        if image == false then bigPicture = nil end
        return
    end
    local scale = math.min(width / w, height / h)
    w, h = w * scale, h * scale
    local x, y = (view.left + right - w) / 2, (view.top + view.bottom - h) / 2
    rect = { view.left, view.top, right, view.bottom }
    DrawRect(view.left, view.top, right, view.bottom, 0x00000099)
    DrawImage(image, x, y, x + w, y + h)
    if ClickArea(view.left, view.top, right, view.bottom, { pad = "View" }) and wasBigPicture then bigPicture = nil end
    if padOn then
        local size = px(16)
        local kh = keysHeight(size)
        local keys = PadKeysSize("View", kh)
        local tw, th = TextSize("Close", size)
        local lineW = keys + px(8) + tw
        local lx, ly = (view.left + right - lineW) / 2, math.min(y + h + px(12), view.bottom - kh - px(12))
        DrawPadKeys("View", lx, ly, kh)
        DrawText("Close", lx + keys + px(8), ly + (kh - th) / 2, size, 0xFFFFFFFF)
    end
end

local function toggleRoutes(kind, routes)
    if shown_routes[kind] then
        shown_routes[kind] = nil
    else
        shown_routes[kind] = routes
    end
end

-- top to bottom, gives back how tall it is; with draw off it only measures,
-- so the pictures can be made smaller when it doesn't fit
local function layout(info, x0, y0, width, maxPicture, draw)
    local text, small, big = px(16), px(14), px(20)
    local inner = width - px(32)
    local x, y = x0 + px(16), y0 + px(16)
    local open = guide.open
    local point = open.point

    local kind = catalog.typeOf[point.type]
    local nameHeight = textBlock(kind and kind.name or "Marker", x, y, big, theme.text, inner - px(40), draw)
	if draw then
        if button(x + inner - px(30), y - px(2), x + inner, y + px(28), "X", text) then
            guide.close()
            return 0
        end

        local routes = {}
        for _, route in ipairs(catalog.routes or {}) do
            if route.category == point.type then routes[#routes + 1] = route end
        end 

        if #routes > 0 then
            local on = shown_routes[point.type] ~= nil
            local label = "Routes (" .. #routes .. ")"
            if button(x + inner - px(100), y - px(2), x + inner - px(36), y + px(28), label, text, { active = on }) then
                toggleRoutes(point.type, routes)
            end
        end
    end
    y = y + math.max(nameHeight, px(28)) + px(10)

    local count = #open.stack
    if count > 1 then
        local rowHeight = padOn and px(32) or px(26)
        if draw then
            -- the next one shows from the next frame, this one is drawn whole
            local _, used = arrows(x + inner, y, text, { "LB", "RB" },
                function() nextAt = open.at - 1 end, function() nextAt = open.at + 1 end)
            local _, th = TextSize("1", text)
            textBlock(open.at .. " of " .. count .. " here", x, y + (rowHeight - th) / 2, text, theme.muted, inner - used - px(10), true)
        end
        y = y + rowHeight + px(10)
    end

    local isCollected = collected.has(point.id)
    local markHeight = padOn and px(36) or px(32)
    if draw and button(x, y, x + inner, y + markHeight, isCollected and "Collected, tap to undo" or "Mark as collected", text,
        { primary = not isCollected, pad = "Up" }) then
        collected.set(point.id, not isCollected)
    end
    y = y + markHeight + px(14)

    if PermissionState("network") ~= "allowed" then
        return y + textBlock("Comments need Network Access, on this extension's Permissions tab.", x, y, text, theme.muted, inner, draw) + px(16) - y0
    end
    if info == false then
        return y + textBlock("No comments for this one.", x, y, text, theme.muted, inner, draw) + px(16) - y0
    end
    if not info or info.failed then
        local message = info and "Couldn't load the comments, trying again in a bit." or "Loading the comments..."
        return y + textBlock(message, x, y, text, theme.muted, inner, draw) + px(16) - y0
    end

    -- View shows the comment's picture big, or this one when it has none
    local shownComment = info.comments[math.max(1, math.min(commentAt, #info.comments))]
    local commentPicture = shownComment and shownComment.picture and shownComment.picture ~= ""
    local image, w, h = picture(info.picture, inner, maxPicture)
    if image then
        if draw then drawPicture(image, info.picture, x + (inner - w) / 2, y, w, h, not commentPicture) end
        y = y + h + px(10)
        if not commentPicture then y = y + keyLine("View", "Big picture", x, y, text, draw) end
    end
    if info.text ~= "" then
        y = y + textBlock(info.text, x, y, text, theme.text, inner, draw) + px(12)
    end

    local comments = info.comments
    if #comments == 0 then
        if info.text == "" and not info.picture then
            y = y + textBlock("No comments for this one yet.", x, y, text, theme.muted, inner, draw) + px(6)
        end
        return y + px(16) - y0
    end

    -- one comment at a time, < and > step through them
    commentAt = math.max(1, math.min(commentAt, #comments))
    if draw then
        DrawRect(x, y, x + inner, y + 1, theme.line)
        local used = 0
        if #comments > 1 then
            used = select(2, arrows(x + inner, y + px(8), text, { "Menu+LB", "Menu+RB" },
                function() commentAt = commentAt == 1 and #comments or commentAt - 1 end,
                function() commentAt = commentAt == #comments and 1 or commentAt + 1 end))
        end
        textBlock("From appsample  " .. commentAt .. " / " .. #comments, x, y + px(12), text, theme.muted, inner - used - px(10), true)
    end
    y = y + (padOn and px(50) or px(44))

    local comment = comments[commentAt]
    image, w, h = picture(comment.picture, inner, maxPicture)
    if image then
        if draw then drawPicture(image, comment.picture, x + (inner - w) / 2, y, w, h, true) end
        y = y + h + px(8)
        y = y + keyLine("View", "Big picture", x, y, text, draw)
    end
    if comment.text ~= "" then
        y = y + textBlock(comment.text, x, y, text, theme.text, inner, draw) + px(6)
    end
    y = y + textBlock(comment.author .. "  " .. comment.date .. "  +" .. comment.likes, x, y, small, theme.muted, inner, draw)
    return y + px(16) - y0
end

-- under its marker, or above it when there's more room there; made to fit:
-- the pictures get smaller first, past that the bottom is cut off
function guide.draw(view, half)
    rect = nil
    local open = guide.open
    if not open then return end
    theme = GetTheme()
    local _, _, reach = GetMousePosition()
    padOn = reach ~= nil and reach > 0
    local info = GetPointGuide(open.point.id)
    local markerX = view.centerX + (open.point.x - view.lng) / view.unitsPerPixel
    local markerY = view.centerY + (open.point.y - view.lat) / view.unitsPerPixel

    -- a game panel or the game's own list of the markers on a spot opening
    -- or closing, the gear goes while one is open
    for _, key in ipairs({ "panel", "gear" }) do
        if view[key] ~= "unsure" then
            open[key] = open[key] or view[key]
            if view[key] ~= open[key] then
                guide.close()
                return
            end
        end
    end

    -- the map's centre in pixels from where it was at the open; a zoom round
    -- a point off the centre moves it too, at most this far
    local upp = view.unitsPerPixel
    local zoomed = open.upp and math.abs(math.log(upp / open.upp)) or 0
    local reach = math.sqrt((view.right - view.left) ^ 2 + (view.bottom - view.top) ^ 2) / 2 * zoomed
    if not open.upp or zoomed > ZOOM_RESTARTS then
        open.lng, open.lat, open.upp = view.lng, view.lat, upp
    elseif math.abs(view.lng - open.lng) / upp > MOVE_CLOSES + reach or math.abs(view.lat - open.lat) / upp > MOVE_CLOSES + reach then
        guide.close()
        return
    end

    k = GetSetting("guideScale") / 100
    local right = view.panelLeft or view.right
    local width = math.min(px(400), right - view.left - GAP * 2)
    local x0 = math.max(view.left + GAP, math.min(markerX - width / 2, right - width - GAP))
    local below = view.bottom - GAP - (markerY + half + GAP)
    local above = (markerY - half - GAP) - (view.top + GAP)
    local room = math.max(below, above)

    local maxPicture = px(240)
    while maxPicture > px(120) and layout(info, x0, 0, width, maxPicture, false) > room do
        maxPicture = maxPicture - px(20)
    end
    local height = math.min(layout(info, x0, 0, width, maxPicture, false), room)
    local y0 = below >= height and markerY + half + GAP or markerY - half - GAP - height
    y0 = math.max(view.top + GAP, math.min(y0, view.bottom - GAP - height))
    local x1, y1 = x0 + width, y0 + height

    local wasBigPicture = bigPicture ~= nil
    ClickArea(x0, y0, x1, y1)
    rect = { x0, y0, x1, y1 }
    DrawRect(x0, y0, x1, y1, theme.panel, { rounding = px(12) })
    DrawRect(x0, y0, x1, y1, theme.cardLine, { rounding = px(12), outline = 1.5 })
    PushClipRect(x0, y0, x1, y1)
    layout(info, x0, y0, width, maxPicture, true)
    if nextAt and guide.open then show(nextAt) end
    nextAt = nil
    PopClipRect()
    if bigPicture then drawBig(view, right, wasBigPicture) end
end

return guide
