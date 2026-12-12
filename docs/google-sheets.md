# Google Sheets sync

The finish gate keeps every run itself; the Sheet is a backup and a place to look at trends.
Syncing happens at home, not at the pitch.

## One-off setup

1. Create a new Google Sheet (keep it private: it holds children's names).
2. **Extensions > Apps Script**. Delete what's there and paste in
   [`google-sheets/Code.gs`](../google-sheets/Code.gs).
3. Change `SECRET_KEY` at the top to a password of your own. Save.
4. Choose the `setup` function and press **Run**. Allow the permissions it asks for.
   This creates the **Players**, **Runs** and **Summary** tabs.
5. **Deploy > New deployment > Web app**. Execute as **Me**, who has access **Anyone**. Deploy and copy the URL ending in `/exec`.
   (Only someone with the URL *and* the key can add runs.)
6. In the phone app's **Settings**: enter your home Wi-Fi name and password, the `/exec` URL and the key. Save.

## Syncing

- Bring the finish gate home and switch it on (on charge is fine): it looks for your home Wi-Fi
  at start-up and uploads anything new automatically.
- Or press **Sync now** in Settings while connected to the SprintTimer hotspot at home.
- Players added on the Sheet's **Players** tab appear in the app after a sync. Untick **Active** to hide someone.
- Uploads are safe to repeat: runs already in the Sheet are skipped.
- A run deleted in the app after it was synced stays in the Sheet: delete that row by hand.

If you change the script later, use **Deploy > Manage deployments > Edit > New version** so the URL stays the same.
