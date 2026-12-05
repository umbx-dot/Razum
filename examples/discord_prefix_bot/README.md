# Discord prefix bot

This bot replies `Pong!` to `.ping` from the Discord user configured when you start the bot. It replies in the same channel, whether the message came from a server or a DM with the bot.

1. Turn on **Message Content Intent** under **Bot → Privileged Gateway Intents** in the Discord Developer Portal. For server replies, install the bot in that server and give it **View Channel** and **Send Messages** in the channel. [Discord intent settings](https://docs.discord.com/developers/events/gateway#enabling-privileged-intents)
2. Set `DISCORD_BOT_TOKEN` to your bot token and `DISCORD_ALLOWED_USER` to the allowed Discord user ID in the environment where you run the bot.
3. From this directory, run `rz build --profile release`. The driver automatically fetches the pinned `discord` source package on the first build. Git must be on your PATH. Later builds can use `--offline`.

On Windows:

```powershell
.\build\windows-x64\release\bot.exe
```

On Linux:

```sh
./build/linux-x64/release/bot
```

Wait for `Discord bot ready`, then send `.ping`. Linux needs a WSS-enabled `libcurl.so.4`. [Discord package guide](../../docs/discord.md)
