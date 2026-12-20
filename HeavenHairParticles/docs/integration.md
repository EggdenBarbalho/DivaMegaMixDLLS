# Integrating the effect into HEAVEN

The DLL and the particle archive work together. In your mod folder, place
`HeavenHairParticles.dll` beside `config.toml` and copy `heaven_miku_dlc.farc`
to `rom/particle/`. Add the DLL to the existing list in `config.toml`.
For a standalone configuration the relevant entries are:

```toml
include = ["."]
dll = ["HeavenHairParticles.dll"]
```

Merge these entries into `rom/mod_pv_db.txt` for HEAVEN (PV 47952).
If the field already contains other effects, use free indices and update
the list length to include all entries. Check the alternate PV database
as well if you ship a console-style chart.

```ini
pv_47952.field.01.effect_rs_list.0=heaven_miku_dlc
pv_47952.field.01.play_eff_list.0=HEAVEN_DLC_L_B_HAIR_04
pv_47952.field.01.play_eff_list.1=HEAVEN_DLC_L_B_HAIR_06
pv_47952.field.01.play_eff_list.2=HEAVEN_DLC_L_B_HAIR_08
pv_47952.field.01.play_eff_list.3=HEAVEN_DLC_R_B_HAIR_04
pv_47952.field.01.play_eff_list.4=HEAVEN_DLC_R_B_HAIR_06
pv_47952.field.01.play_eff_list.5=HEAVEN_DLC_R_B_HAIR_08
pv_47952.field.01.play_eff_list.length=6
```

Restart the game and play the PV with a compatible twin-tail hairstyle.
Check that bursts follow both tails during arm movement and stop when idle.
If an anchor cannot be resolved, the plugin hides its effect.
