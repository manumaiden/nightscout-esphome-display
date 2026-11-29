# Starter kit: Nightscout + LibreLinkUp

Optional. If you already run Nightscout, skip this: the display only needs its URL and a
read-only token.

This stack runs three containers:

| Service | Image | Role |
|---|---|---|
| `mongo` | `mongo:4.4.29` | Database of Nightscout (data in the `mongo-data` volume) |
| `nightscout` | `nightscout/cgm-remote-monitor:15.0.9` | Web page and API on port 1337 |
| `librelink-up` | `timoschlueter/nightscout-librelink-up:v3.3.0` | Copies readings from LibreLinkUp to Nightscout every 5 min |

Requirements: Docker with Compose v2, any x86_64 or ARM64 host that stays on (the stack used about
130 MB of RAM in testing, MongoDB can grow up to its 256 MB cache). Nightscout is served over plain HTTP:
keep it on your LAN or put it behind your own HTTPS reverse proxy before exposing it to the internet.

## 1. Configure

```bash
cd server
cp .env.example .env && chmod 600 .env
openssl rand -base64 18          # paste it as API_SECRET
printf '%s' 'the-API_SECRET-you-chose' | sha1sum | cut -d' ' -f1   # paste it as API_SECRET_SHA1
```

Then fill in `LINK_UP_USERNAME`, `LINK_UP_PASSWORD`, `LINK_UP_REGION` and `TZ` in `.env`.
**Use the LibreLinkUp (follower) account**, not the LibreLink account of the sensor wearer: they are two
different accounts with different passwords. The wearer invites the follower from the LibreLink app; the
follower accepts the invitation and the terms in the LibreLinkUp app once.

## 2. Start

```bash
docker compose up -d
docker compose ps                  # all three "healthy" / "running" after ~1 min
docker compose logs -f librelink-up
```

The bridge logs a successful upload every 5 minutes. A `401` means `API_SECRET_SHA1` does not
match `API_SECRET`.

## 3. Create a read-only token for the display

The display never gets the `API_SECRET`. It gets the token of a Subject that can only read.

1. Open `http://<host>:1337`, menu (☰) → **Authenticate**, enter the `API_SECRET`.
2. Menu → **Admin Tools** → **Subjects** → **Add new Subject**.
3. Name: `display`, Roles: `readable`, Save.
4. Copy the **Access Token** shown in the list (for example `display-0123456789abcdef`).

Check it from any computer on the LAN:

```bash
NS_URL=http://<host>:1337 NS_TOKEN=display-0123456789abcdef scripts/ns-check.sh
```

The last line must say `OK` (latest reading less than 15 minutes old).

## Troubleshooting the bridge (`docker compose logs librelink-up`)

| Log line | Cause | Fix |
|---|---|---|
| `incorrect username/password` | Wrong LibreLinkUp credentials | Check `LINK_UP_USERNAME`/`LINK_UP_PASSWORD`. A password with `$` must be in single quotes in `.env` |
| `Logged in` then `No LibreLink Up connection found` | You used the account of the **LibreLink** app (the sensor wearer), not of **LibreLinkUp** (the follower) | Use the account you log in with in the LibreLinkUp app, which must show the wearer under *Connections* |
| `Logged in`, then a 401 error when reading the connections | Abbott asks to accept new terms of use | Open the LibreLinkUp app on the phone and accept them |
| `401` when uploading | `API_SECRET_SHA1` is not the SHA1 of `API_SECRET` | Recompute it (command in `.env.example`) and `docker compose up -d` |
| `The specified Patient-ID was not found` | Wrong `LINK_UP_CONNECTION` | Leave it empty, or copy the ID the log prints |

The bridge polls every 5 minutes and logs nothing in between. On first start it also uploads the last
~12 hours (one reading every 15 minutes, without trend arrows).

## Update and backup

```bash
docker compose pull && docker compose up -d     # after changing the image tags
docker compose exec -T mongo mongodump --archive --gzip --db nightscout > nightscout-$(date +%F).archive.gz
docker compose exec -T mongo mongorestore --archive --gzip < nightscout-YYYY-MM-DD.archive.gz   # restore
```

## Notes

- **Sensor age**: the bridge uploads only glucose readings, not a "Sensor Start". The display
  then hides the sensor age. You can add one by hand in Nightscout (Careportal → Sensor Start).
- **LibreLinkUp** has no public API: the bridge uses the same endpoints as the app, which can
  change or stop working without notice.
