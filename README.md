# Artillery Game

An online, turn-based artillery game in the style of Worms, GunBound and DDTank, made in C++ with Unreal Engine 5.9.

This is a study project for my portfolio. I made it to practice online games in Unreal C++. It is not a finished product, and I don't intend to make money from it.

**Working now:** rooms with a code on the local network, teams of up to 4v4, bots and terrain that breaks. **Not working yet:** playing over the internet. See [PLAN.md](PLAN.md) for progress.

## What does not come with the download

| Missing | Why | What to do |
|---|---|---|
| `Config/UserEngine.ini` | It holds private Epic Online Services (EOS) credentials | [Create your own](#set-up-epic-online-services). Not needed for the local network |
| `Binaries`, `Intermediate`, `DerivedDataCache`, `Saved` | Unreal creates them on each PC | Nothing. They appear when you build and open the project |

## Open the project

You need Windows, [Git](https://git-scm.com) with [Git LFS](https://git-lfs.com), Unreal Engine 5.9, and Visual Studio 2022 or newer with the **Game development with C++** workload.

1. Clone the project. Don't use GitHub's **Download ZIP**, because it can leave out the maps and models, which are stored in Git LFS.

   ```powershell
   git lfs install
   ```

   ```powershell
   git clone https://github.com/PedroCS1/ue_artillery_game.git
   ```

2. Open `artillery_game.uproject`. When Unreal offers to rebuild the missing modules, click **Yes**.
3. In the Content Browser, open the map `Content/Artillery/Maps/Lvl_MainMenu`, then press **Play**.

You can now play alone with bots, or with other PCs on the same network. No credentials are needed for this.

## Set up Epic Online Services

Only needed to work on online play. Players never need an Epic account, but you need a free one to create the credentials.

1. **Get your credentials.** Follow steps 1 to 3 of the [EOS guide](Docs/EOS_SETUP.md). You will have a Product ID, Sandbox ID, Deployment ID, Client ID and Client Secret.
2. **Make an encryption key.** This prints 64 characters:

   ```powershell
   [guid]::NewGuid().ToString('N') + [guid]::NewGuid().ToString('N')
   ```

3. **Create the file `Config/UserEngine.ini`** with this text, and replace each `PASTE_...` part. Keep the last line as one line:

   ```ini
   [/Script/OnlineSubsystemEOS.EOSSettings]
   DefaultArtifactName=ArtilleryGame
   bUseEAS=False
   bUseEOSConnect=True
   +Artifacts=(ArtifactName="ArtilleryGame",ClientId="PASTE_CLIENT_ID",ClientSecret="PASTE_CLIENT_SECRET",ProductId="PASTE_PRODUCT_ID",SandboxId="PASTE_SANDBOX_ID",DeploymentId="PASTE_DEPLOYMENT_ID",ClientEncryptionKey="PASTE_ENCRYPTION_KEY")
   ```

4. **Restart the editor**, then [check that EOS accepts the values](Docs/EOS_SETUP.md#5-check-that-eos-accepts-them).

> **Never commit your credentials.** Git already ignores `Config/UserEngine.ini`. Don't type the values into Project Settings, because Unreal would save them in `Config/DefaultEngine.ini`, which git does track.

## More

- [PLAN.md](PLAN.md): features, technical choices and progress
- [Docs/EOS_SETUP.md](Docs/EOS_SETUP.md): the full EOS guide, with common problems

Made by Pedro Cavalcanti de Sousa: [LinkedIn](https://www.linkedin.com/in/pedro-cavalcanti-de-sousa-aa274091), [itch.io](https://pedrocs.itch.io/)
