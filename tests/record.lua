local obs = obslua
local step = 0
local volumes = {[3]=100, [7]=50, [11]=0, [15]=10, [19]=10, [23]=0}
local modes = {[15]=1, [19]=2, [23]=2}
local function advance()
    step = step + 1
    if step == 1 then
        obs.obs_frontend_recording_start()
    elseif volumes[step] then
        local tr = obs.obs_frontend_get_current_transition()
        assert(obs.obs_source_get_id(tr) == "explosion_transition", "Wrong transition")
        print("testing explosion_transition")
        local opts = obs.obs_data_create()
        obs.obs_data_set_int(opts, "volume", volumes[step])
        obs.obs_data_set_int(opts, "monitoring", modes[step] or 0)
        obs.obs_data_set_bool(opts, "shake", step ~= 7)
        obs.obs_source_update(tr, opts)
        obs.obs_data_release(opts)
        obs.obs_source_release(tr)
        local scene = obs.obs_get_source_by_name(step % 8 == 7 and "Day" or "Night")
        obs.obs_frontend_set_current_scene(scene)
        obs.obs_source_release(scene)
    elseif step == 27 then
        obs.obs_frontend_recording_stop()
        obs.timer_remove(advance)
    end
end
function script_load(settings)
    obs.timer_add(advance, 1000)
end
