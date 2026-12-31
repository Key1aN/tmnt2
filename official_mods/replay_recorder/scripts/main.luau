--!strict
-- OpenNexus Official Mod: Replay Recorder UI
onx.ui.register_timeline("ui:replay_hud", "ui/replay_hud.ui.json")
onx.log("Replay Recorder UI registered.")

onx.events.on("replay_saved", function(path)
    onx.ui.notify("Replay Saved", tostring(path))
end)
