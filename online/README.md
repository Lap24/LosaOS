# online/

Everything Losa OS uses to talk to servers: server list, connection API, the Online app.

## Owner-only protection

Files here are **sealed** with an RSA signature. `buildiso.ps1` verifies the seal on every build.

| Command | Who | What it does |
|---|---|---|
| `buildiso.ps1 -OwnerInit` | the owner, once | creates a key pair. Public key -> `online/owner.pub.xml` (commit it). Private key -> `online.owner.key.xml` in the repo root (**never commit, never share**). Prints the key fingerprint. Seals the folder. |
| `buildiso.ps1 -SealOnline` | the owner | re-signs after the owner edits files here (`online.lock` + `online.sig`) |
| `buildiso.ps1` | everyone | builds; **warns** if online/ is unsealed, **fails** if it was changed after sealing |
| `buildiso.ps1 -Final -OwnerFingerprint <hex>` | release builder | final ISO: fails unless online/ is sealed **and** the signing key matches the fingerprint the owner gave you |

This makes tampering detectable and makes final ISOs impossible to produce with altered files. It is
not access control by itself: pair it with the included `.github/CODEOWNERS` (set the owner handle) and a
branch-protection rule "require review from code owners" on your Git host.
