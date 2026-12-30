# How to create the EOS credentials

This guide gets the Epic Online Services (EOS) credentials that the game needs for playing over the internet. Without them, rooms only work on the local network.

**Players do not need an Epic account.** Each PC gets an anonymous ID from EOS (a "Device ID"). Only you, the developer, need an Epic account, to use the portal.

At the end you will have these values saved on your PC:

| Value | Where it comes from |
|---|---|
| Product ID | Created with the product (step 1) |
| Sandbox ID | Created with the product (step 1) |
| Deployment ID | Belongs to the sandbox (step 1) |
| Client ID | Created with the client (step 2). Starts with `xyz` |
| Client Secret | Created with the client (step 2) |
| Encryption key | You make it yourself (step 4) |

> **Keep the Client Secret out of git.** This repository is public. Step 4 saves the values in a file that git ignores. Do not put them in `Config/DefaultEngine.ini`, which is in git.

## 1. Create the organization and product

1. Open the [Epic Developer Portal](https://dev.epicgames.com/portal) and sign in with your Epic Games account.
2. The first time, the portal asks you to create an organization. Your own name is fine. You become its owner.
3. In the left menu, under **Your Products**, click **Create Product**.
4. Name it, for example `Artillery Game`, and click **Create**.

The portal creates a public sandbox for the product.

## 2. Create the client

The client is the game itself. Its policy says what it may do.

1. Click your product, then **Product Settings**, then the **Clients** tab. If it shows agreements, read and accept them, or parts of the page stay hidden.
2. Scroll down to **Client policies** and click **Add new client policy**.
3. Fill it in:
   - **Client policy name:** `ArtilleryPlayer`
   - **Client policy type:** `Peer2Peer`. This is Epic's ready-made policy for games hosted by a player, like this one.
   - **User required:** ticked
4. Click **Add new client policy**.
5. Scroll to **Clients** and click **Add new client**.
6. Name it `ArtilleryGameClient`, choose the `ArtilleryPlayer` policy and click **Add new client**. Leave the IP allow list and redirect URL empty.

> **Never use the `TrustedServer` policy in the game.** It is for private servers, and anyone with a copy of the game could misuse it.

## 3. Copy the values

1. Click your product, then **Product Settings**. The first tab is **SDK Download & Credentials**.
2. Copy the **Product ID**, **Sandbox ID**, **Deployment ID**, **Client ID** and **Client Secret**.

The Sandbox ID and Deployment ID must belong together. If you see several sandboxes, use the public one, named after your product, and a deployment from that sandbox. The **Sandboxes** tab shows which deployment is in which sandbox, and has **New deployment** if there is none.

If the Client ID does not start with `xyz`, you probably copied the BuildPatch Tool (BPT) one. That is for uploading to the Epic Games Store.

## 4. Save the values on your PC

1. Make an encryption key by running this in PowerShell. It prints 64 characters:

   ```powershell
   [guid]::NewGuid().ToString('N') + [guid]::NewGuid().ToString('N')
   ```

   EOS uses it to encrypt files in cloud storage. The game does not use cloud storage yet, but keep the same key from now on: files saved with one key cannot be read with another.

2. Create `Config/UserEngine.ini` with this text, and replace each `PASTE_...` part. Keep the quotes, and keep `+Artifacts=(...)` on one line.

   ```ini
   [/Script/OnlineSubsystemEOS.EOSSettings]
   +Artifacts=(ArtifactName="ArtilleryGame",ClientId="PASTE_CLIENT_ID",ClientSecret="PASTE_CLIENT_SECRET",ProductId="PASTE_PRODUCT_ID",SandboxId="PASTE_SANDBOX_ID",DeploymentId="PASTE_DEPLOYMENT_ID",ClientEncryptionKey="PASTE_ENCRYPTION_KEY")
   ```

3. Check that git ignores the file. The project's `.gitignore` already lists it. This should print a line ending in `Config/UserEngine.ini`. If it prints nothing, fix `.gitignore` before you commit:

   ```powershell
   git check-ignore -v Config/UserEngine.ini
   ```

Keep a copy of the encryption key somewhere safe, such as a password manager. Epic does not store it.

## 5. Check that EOS accepts them

1. Restart the editor, open the map `Content/Artillery/Maps/Lvl_MainMenu` and press **Play**.
2. Click **PLAY**, then **CREATE A ROOM**.

- **It works** if the top of the lobby says `ROOM` and the code, and nothing else.
- **Something is wrong** if it also says **(local network only)**. Open **Window > Output Log**, search for `LogEosRooms`, and see [Problems](#problems).

## Testing with other people

Anyone with the game can join, with no invitation to your organization and no brand review by Epic.

The anonymous ID belongs to the PC, so two copies of the game on one PC would be the same player. To test on one PC, create the room in the first copy, then start the second one with `-NewPlayerId`, which gives it a new ID. This does not work in Shipping builds. Two PCs on different internet connections are still the best test. A player who changes PC gets a new ID, which is fine here because the game saves nothing per player.

## Problems

| Problem | Likely cause |
|---|---|
| The room says "local network only" and the log has no `LogEosRooms` lines | `Config/UserEngine.ini` is missing, misnamed or incomplete, or the game was not restarted |
| `client_not_found` in the log | The Client ID is wrong |
| `EOS_ClientPolicyMissingAction` in the log | The client's policy does not allow that feature. Check that it uses `Peer2Peer` |
| `EOS_InvalidCredentials` in the log | Client ID or Client Secret copied wrong |
| `Could not log in` with `no_connection` | The PC is offline, or a firewall blocks the game |
| Room not found, but it exists | The two games are different versions, or one of them is on the local network only |

**If the Client Secret ever reaches GitHub:** treat it as leaked, even if you delete the commit. Create a new client (steps 2 and 3), use its values, and remove the old client.

## How the game uses them

- `EosRooms.cpp` reads `Config/UserEngine.ini`, logs in with the PC's anonymous ID, and opens each room as an EOS lobby that others find by its code.
- Players connect to the host through EOS, so nobody has to open ports on their router.
- If there are no credentials, or the login fails, the room opens on the local network instead.
- Unreal's `OnlineServicesEOSGS` plugin does the work. `OnlineSubsystemEOS` stays disabled, because it cannot log in with an anonymous ID.
- **Packaged games contain the credentials**, because they cannot go online without them. Anyone can extract them, which is why the policy in step 2 matters.

## Sources

Epic's pages, read on 28 December 2026. Menu names may change.

- [Set up your account](https://dev.epicgames.com/docs/epic-online-services/eos-get-started/get-started-guide/set-up-account-and-download-eos-sdk)
- [Clients and client policies](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-guide), and the [list of policies and errors](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-reference)
- [Products, sandboxes and deployments](https://dev.epicgames.com/docs/dev-portal/product-management)
- [Online Subsystem EOS in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine)
