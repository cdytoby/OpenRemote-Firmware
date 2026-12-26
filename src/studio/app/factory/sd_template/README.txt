OpenRemote SD Card
Selected versions are recorded in /config/version.json.

Required format:
- FAT32, shown as MS-DOS (FAT) on macOS
- Master Boot Record partition map
- Do not use ExFAT or GUID Partition Map

OpenRemote Studio preserves an existing runtime.json, devices, activities,
macros, custom icons, custom themes and backups when refreshing a used card.

Settings are in the folder config, and move with the card:
- settings.json: the remote's settings
- credentials.json: Wi-Fi networks and logins. ANYONE WITH THE CARD CAN READ THEM
- bluetooth.json: Bluetooth pairings, usable by the same remote only
- runtime.json: devices, activities, macros and pages
Files called .previous.json are the version before.

Folders:
- activities, devices, macros, config: what you set up
- backups: backups made on the remote or in WebConfig
- icons, themes: Default comes with Studio, Custom is yours
- irdb: the infrared database, optional
- firmware: a spare copy of the firmware, optional
- www: WebConfig, as index.html
- logs, tmp: used by the remote
