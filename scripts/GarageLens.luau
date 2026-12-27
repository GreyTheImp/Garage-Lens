-- Garage Lens. VISE with phone, events and native support, game profile 1.0.2.1.
-- Only inspect the next message. Never remove, change, or synthesize input.
local phone = vise.gameui and vise.gameui.phone
if not (phone and phone.is_open and vise.events and vise.events.emit and vise.native and vise.native.call and vise.on_tick and buffer) then
    vise.log("Garage Lens: missing VISE phone, event or native support. Check the Luau plugin.")
    return
end
local emit = vise.events.emit
local packet = buffer.create(64)
local live, active, sub, elapsed, previous = false, false, false, 0, nil
local firstFocus = nil
-- The game stops its ticks while the pause menu is open. A long gap in real
-- time is therefore a pause: the phone may then look closed for a moment.
local lastClock, resumed = nil, 0
local function reset()
    firstFocus = nil
    active, sub, previous = false, false, nil
    emit("GLNative:clear")
end
local function update(dt)
    local clock = vise.time.clock()
    if lastClock and clock - lastClock > 0.7 then resumed = 1.5
    else resumed = math.max(0, resumed - dt) end
    lastClock = clock
    if not phone.is_open() then
        if live and resumed > 0 then return end
        if live then reset() end
        live = false
        return
    end
    if not live then reset() elapsed = 1 live = true end
    elapsed += dt
    if elapsed >= 0.20 then emit("GLNative:pulse") elapsed = 0 end
    buffer.fill(packet,0,0)
    local ok, has = pcall(vise.native.call, "UIEVENTS::EVENTS_UI_PEEK_MESSAGE", "u32,buf->b", 0xC44A10D7, packet)
    if not ok or type(has) ~= "boolean" then
        reset()
        return false
    end
    -- The phone sometimes reuses its initial selection without a focus event.
    -- Wait for the normal event first. The ASI also requires a verified garage list.
    if active and not sub and firstFocus then
        firstFocus -= dt
        if firstFocus <= 0 and not has then
            firstFocus = nil
            emit("GLNative:row", 0)
        end
    end
    if not has then previous = nil return end
    local kind, index, key = buffer.readu32(packet,0), buffer.readu32(packet,4), buffer.readu32(packet,8)
    local tag = string.format("%x:%x:%x", kind, index, key)
    if previous == tag then return end
    previous = tag
    if kind == 0xB841988C then
        firstFocus = nil
        if key == 0xE15DE0A1 then
            -- Always refresh. This also handles a modified garage or a different player.
            active, sub, firstFocus = true, false, 0.42
            emit("GLNative:begin")
        elseif active and key == 0x2550B557 then
            sub = true
            emit("GLNative:hide")
        elseif active and sub and key == 0x728E4B44 then
            sub = false
            emit("GLNative:hide")
        else
            reset()
        end
    elseif active and not sub and kind == 0x984750E7 then
        if key < 512 and index <= key then firstFocus = nil emit("GLNative:row", key)
        else reset() end
    elseif active and kind == 0xDA4D50F6 then
        emit("GLNative:hide")
    end
end
local unavailable = false
vise.on_tick(function(dt)
    if not unavailable and update(dt) == false then
        unavailable = true
        vise.log("Garage Lens: phone events unavailable")
    end
end)
vise.log("Garage Lens: native phone reader ready")
