# 14: Screenshot history rewrite (14 Dec 2026)

The branch had 406 MB of full-size PNG screenshots in its history (16-bit, up to 2.9 MB each), plus 30 MB of design boards. A clone of the fork pulled all of it. The user asked to "murder the old screenshots and replace them with compressed ones".

## Steps

1. **Backup:** `git bundle create <scratchpad>/touchttd-before-rewrite.bundle mobile-shell master android-…` (1.2 GB, verified with `git bundle verify`). A glob such as `'refs/tags/android-*'` gives "Refusing to create empty bundle"; list the tags with `$(git tag -l 'android-*')`.
2. **Release tags:** fetched from the fork (`git fetch <url> 'refs/tags/android-*:refs/tags/android-*'`). They weren't local, and they must be rewritten with the branch.
3. **Compressed every PNG blob once, ahead of time:**
   - All PNG blobs under `docs/` in `master..mobile-shell`: 488 unique blobs (`git rev-list --objects` filtered by path).
   - Each was converted with `convert in -resize '1222x>' -strip -colors 256 PNG8:out` into a cache named by blob id, 8 in parallel (2 minutes). The original was kept when the result wasn't smaller.
   - The 35 design boards (`docs/mobile/handoffs/`) were converted **without** the resize: they are up to 2680 px wide with small text.
   - 489 MB became 103 MB.
4. **The rewrite:** `git filter-repo` (from apt, `git-filter-repo`), run on the branch only:
   ```
   git filter-repo --force --refs mobile-shell android-… ^master \
     --replace-text replace.txt \
     --blob-callback "p = CACHE + blob.original_id.decode(); blob.data = open(p,'rb').read() if os.path.exists(p) else blob.data"
   ```
   - `replace.txt` also replaced the old private addresses (Tailscale IPs, server hostname) in every past version of the docs with placeholders.
   - The run took 27 s. `^master` keeps upstream's 33,000 commits out of it.
5. **Checks:**
   - Still 256 commits on top of `master`.
   - `git diff <old head> <new head> -- src` is empty.
   - Every `android-*` tag is an ancestor of the new branch.
   - `git grep` over the branch's commits finds no private address.
6. **Force-pushed** `mobile-shell` and the seven `android-*` tags. The GitHub releases kept their APKs: they follow the tag name.
7. **Old hashes:**
   - The hashes cited in the docs (34) and in four release notes were changed to the new ones.
   - The full map is in [`history-rewrite-commit-map.txt`](history-rewrite-commit-map.txt).
   - APK file names from before the rewrite (`TouchTTD-<hash>-…apk`) carry old hashes; look them up there.

## Findings

- `git filter-repo` without a fresh clone needs `--force`. With `--refs` it left the `origin` remote alone (a full run removes it). Push by URL as usual.
- `--blob-callback` sees only the blob, not its path. To touch only some files, list their blob ids first and match on `blob.original_id`.
- `--replace-text` skips binary blobs, so the same run can recompress images and edit text.
- OpenTTD draws with a 256-colour palette, so PNG8 loses nearly nothing. Only Glass/Frosted blur gradients get some dithering.

## Tips

- **Anyone with an old clone** should re-clone, or `git fetch && git reset --hard origin/mobile-shell` on a clean tree. Merging the old history back in would restore the big files.
- **New screenshots:** run the `convert` line above before committing (CLAUDE.md, "The repo is public").
