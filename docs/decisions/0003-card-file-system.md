# Decision 3: card file system

**Status:** proposed, 2026-12-20

## Context

Cards above 32 GB are sold formatted as exFAT. ESP-IDF ships with exFAT switched off, has no normal setting to turn it on, and tells you to review licensing before you do. Yet "buy a big card and copy photos onto it" is the heart of this product.

## Decision

- Use FAT32 for every card size. The format itself allows volumes up to 2 TB.
- When the frame sees an exFAT or blank card, it explains the problem and offers to prepare the card. It says plainly that this erases everything on it.
- The guide tells people to put a new card in the frame **first**, then copy photos.
- Pexar, the closest product, also asks for FAT32 on cards up to 1 TB.
- Keep exFAT as a build option that is off by default, so a builder can choose it for themselves.

## What this costs us

Someone who fills a new 128 GB card on a computer and then puts it in the frame will be told it cannot be read. That is the worst moment in the whole experience. The message on screen has to be excellent, and the frame must never erase without a clear yes.

## To revisit

Before any kit is sold, get proper advice on exFAT licensing. If it can be switched on safely, do it, because it removes the worst moment above. This document is not legal advice.
