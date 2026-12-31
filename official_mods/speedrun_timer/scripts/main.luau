--!strict
-- OpenNexus Official Mod: Speedrun Timer / LiveSplit
local splitCount = 0

onx.events.on("stage_start", function(stageId)
    onx.log("Speedrun Timer started on " .. tostring(stageId))
end)

onx.events.on("stage_clear", function(stageId)
    splitCount = splitCount + 1
    onx.log("Split #" .. tostring(splitCount) .. " cleared: " .. tostring(stageId))
end)
