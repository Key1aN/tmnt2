--!strict
-- OpenNexus Official Mod: Training / Practice Mode (separate from pure vanilla base)
onx.log("Training / Practice Mode loaded.")

onx.events.on("stage_start", function(stageId)
    onx.player.set_hp(100)
    onx.ui.notify("Training Mode", "Practice active on " .. tostring(stageId))
end)

onx.events.on("training_reset", function()
    onx.player.set_hp(100)
    onx.log("Training encounter reset.")
end)
