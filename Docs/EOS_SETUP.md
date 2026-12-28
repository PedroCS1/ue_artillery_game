# How to create the EOS credentials

This guide gets the Epic Online Services (EOS) credentials that the game needs for playing over the internet. It covers the start of Phase 6 in [PLAN.md](../PLAN.md).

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

> **Keep the Client Secret out of git.** This repository is public. Step 4 saves the values in a file that git ignores. Do not type them into Project Settings, because the editor saves that page to `Config/DefaultEngine.ini`, which is in git.

**These values alone do not put the game online.** The game also needs login code and a few settings, listed under [What comes next](#what-comes-next). Until then, rooms keep working on the local network.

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

2. Create `Config/UserEngine.ini` with this text, and replace each `PASTE_...` part. Keep the quotes, and keep `+Artifacts=(...)` on one line. `bUseEAS=False` is what turns Epic accounts off.

   ```ini
   [/Script/OnlineSubsystemEOS.EOSSettings]
   DefaultArtifactName=ArtilleryGame
   bUseEAS=False
   bUseEOSConnect=True
   +Artifacts=(ArtifactName="ArtilleryGame",ClientId="PASTE_CLIENT_ID",ClientSecret="PASTE_CLIENT_SECRET",ProductId="PASTE_PRODUCT_ID",SandboxId="PASTE_SANDBOX_ID",DeploymentId="PASTE_DEPLOYMENT_ID",ClientEncryptionKey="PASTE_ENCRYPTION_KEY")
   ```

3. Check that git ignores the file. The project's `.gitignore` already lists it. This should print a line ending in `Config/UserEngine.ini`. If it prints nothing, fix `.gitignore` before you commit:

   ```powershell
   git check-ignore -v Config/UserEngine.ini
   ```

4. Restart the editor and open **Edit > Project Settings > Plugins > Online Subsystem EOS**. Your values should be under **Artifacts**. Only look: changing anything on this page can copy the values into `DefaultEngine.ini`.

Keep a copy of the encryption key somewhere safe, such as a password manager. Epic does not store it.

## 5. Check that EOS accepts them

This starts the game with EOS switched on for this one run, without changing the project. If your engine or project is in another folder, change the two paths. Run it in PowerShell, wait about 30 seconds at the main menu, then close the game:

```powershell
& "E:\Unreal\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "E:\Unreal Projects\ue_artillery_game\artillery_game.uproject" -game -windowed -ResX=1280 -ResY=720 -log=EosCheck.log "-ini:Engine:[OnlineSubsystem]:DefaultPlatformService=EOS"
```

Then run this from the project folder:

```powershell
Select-String "Saved\Logs\EosCheck.log" -Pattern "no settings found|instance for: |ErrorCode=|SDK Config Product Update"
```

- **It works** if you see `instance for: EOS` and `SDK Config Product Update Request Successful`.
- **Something is wrong** if you see `no settings found`, `client_not_found` or `EOS_InvalidCredentials`. See [Problems](#problems).

Do not try to host a room in this run. Rooms do not work over EOS until the login code exists.

## Testing with other people

Anyone with the game can join, with no invitation to your organization and no brand review by Epic.

The anonymous ID belongs to the PC, so two copies of the game on one PC would be the same player. Testing an online room takes two PCs. A player who changes PC gets a new ID, which is fine here because the game saves nothing per player.

## Problems

| Problem | Likely cause |
|---|---|
| `no settings found` and `instance for: NULL` in the log | `Config/UserEngine.ini` is missing or misnamed, or `DefaultArtifactName` and `ArtifactName` differ |
| `client_not_found` in the log | The Client ID is wrong |
| `EOS_ClientPolicyMissingAction` in the log | The client's policy does not allow that feature. Check that it uses `Peer2Peer` |
| `EOS_InvalidCredentials` in the log | Client ID or Client Secret copied wrong |
| No values under **Artifacts** in the editor | The file is not at `Config/UserEngine.ini`, or the editor was not restarted |

**If the Client Secret ever reaches GitHub:** treat it as leaked, even if you delete the commit. Create a new client (steps 2 and 3), use its values, and remove the old client.

## What comes next

These are code and project changes, not portal work:

- [ ] Disable the `OnlineServicesEOS` and `OnlineServicesEOSGS` plugins, so that only one EOS stack is used
- [ ] Set `DefaultPlatformService` to `EOS` in `Config/DefaultEngine.ini`, and use the EOS network driver
- [ ] Create the PC's Device ID and log in with it before creating or joining a room. The plugin accepts this login but does not create the ID, so it needs some C++
- [ ] Create the room as an EOS lobby in `RoomSubsystem`
- [ ] Make packaged builds include the credentials. `UserEngine.ini` has only been checked in the editor. A game sent to players always contains its Client ID and Secret, which is why the policy in step 2 matters

## Sources

Epic's pages, read on 28 December 2026. Menu names may change.

- [Set up your account](https://dev.epicgames.com/docs/epic-online-services/eos-get-started/get-started-guide/set-up-account-and-download-eos-sdk)
- [Clients and client policies](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-guide), and the [list of policies and errors](https://dev.epicgames.com/docs/epic-online-services/eos-fundamentals/client-and-client-policy/client-policy-reference)
- [Products, sandboxes and deployments](https://dev.epicgames.com/docs/dev-portal/product-management)
- [Online Subsystem EOS in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/online-subsystem-eos-plugin-in-unreal-engine)
