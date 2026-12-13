# Recurrence Tracker for Tessera

Show a task from [Home Assistant Recurrence Tracker](https://github.com/hjennerway/home-assistant-recurrence-tracker) on a Tessera screen, including the 4-inch Guition. Add one **Recurrence task** tile per task.

## Set up

1. Extract the `recurrence_tracker` folder into Home Assistant's `config/tessera-plugins/` folder. The manifest should be at `config/tessera-plugins/recurrence_tracker/tessera-plugin.yaml`.
2. In Tessera, open the screen's **Plugins** tab. Choose **Add with a link → Test a folder** and enter `/config/tessera-plugins/recurrence_tracker`. Select your screen, add the plugin as a test, then install it from the build queue. The screen needs Tessera plugin API 0.26 or later.
3. Open the screen editor. In the **Plugins** library, add a **Recurrence task** tile and select one of your Recurrence Tracker sensors in the inspector. Repeat for each task you want on screen. Start with 1 × 1 tiles and use a wider tile for a long task name.
4. Use **Name on screen** to set the title on the tile and in its completion prompt. When the field is blank, the screen uses the Home Assistant sensor name. In each tile's **Options**, switch **Show days since** and **Show next due** on or off independently. Both are on by default. The next-due line shows the days remaining or **Due** once the interval has elapsed.

If the plugin is already installed from a folder, replace its files with the new version. Open **Recurrence Tracker** on the screen's **Plugins** tab and select **Build again**. Approve the new Home Assistant action permission if prompted.

If **Build again** reports a permission error, remove **Recurrence Tracker** from the screen and build that change. Keep your Recurrence task tiles in the layout. Add the updated folder again with **Test a folder** and install it. The existing tiles will use the new version. [Tessera plugin installation and removal](https://tessera-maxgramser.on-forge.com/docs/plugins)

## Mark a task done

Tap a task tile, then choose **Mark done** when prompted. Home Assistant's `recurrence_tracker.mark_complete` action sets the selected task's last-completed date to today. The tile updates when Home Assistant sends back the new sensor state. **Cancel** or the close button dismisses the prompt.

If your screen needs permission to send actions, open its ESPHome integration in Home Assistant, choose **Configure**, and enable **Allow the device to perform Home Assistant actions**. [Tessera action settings](https://tessera-maxgramser.on-forge.com/docs/on-the-screen#a-tap-home-assistant-ignores)

## Colours

Tessera uses time elapsed as a percentage of the task's frequency, just like the Home Assistant card. The tile is green below **Warning threshold** (40% by default), amber from that point through **Due threshold** (80% by default), and red above it. Keep a tile background enabled for the colour to show.

If your Lovelace card uses custom `warning_threshold` or `due_threshold` values, enter the same values in that Tessera tile's options. The Home Assistant integration stores those settings on the Lovelace card itself, so the sensor supplies the task's progress and each display keeps its own thresholds.

Changing a sensor name or completing a task in Home Assistant updates the tile through Tessera's existing connection.

See the [Tessera plugin installation guide](https://tessera-maxgramser.on-forge.com/docs/plugins#add-with-a-link) for the folder install flow.
