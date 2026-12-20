# Decision 9: licences

**Status:** accepted, 2026-12-20. Decided by the planning session and told to the project owner, who asked for a public repo with its licences in place.

## Decision

| What | Where | Licence |
|---|---|---|
| Software | `firmware/`, `app/`, `mailbox/`, `installer/`, and every script | [MIT](../../LICENSE) |
| Circuit board | `hardware/` | [CERN-OHL-P-2.0](../../LICENSES/CERN-OHL-P-2.0.txt) |
| 3D parts, guides, pictures and all other documents | `enclosure/`, `docs/`, and every `.md` file | [CC BY 4.0](../../LICENSES/CC-BY-4.0.txt) |

In short: build it, change it, give it away and even sell it. Keep the credit and the licence text.

## Why these

- They are well known, so nobody has to ask what is allowed.
- All three let people sell kits or finished frames. That helps more people to build one, and the project loses nothing, because it sells nothing.
- The other choice was share-alike licences (GPL and CERN-OHL-S), which make others publish their changes. They scare off some people and companies, and this project wants to be easy to pick up.

## Code from others

Code that we use from others keeps its own licence. [THIRD-PARTY.md](../../THIRD-PARTY.md) lists it.

No code from EspFrame. Its licence does not allow commercial use, so it does not fit with ours.

## What a licence does not cover

People who sell kits are responsible for the rules where they sell, such as radio, safety and recycling rules.
