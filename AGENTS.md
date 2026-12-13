# BlueStar600 — project notes

- Design spec: `BlueStar600_Design_Spec.md` (owner co-designed 2026-12-12).
- Implementation plan: `BlueStar600_Implementation_Plan.md`
  (Phase 0 verification research comes before code).
- Acceptance checklist: `BlueStar600_Acceptance_Checklist.md`.
- Modelled on the Studio Electronics Boomstar 5089 architecture from
  published specifications. Original implementation; no Studio
  Electronics code/text/artwork/branding is used. Name is provisional
  (owner may rename before packaging; trademark caution noted in spec).
- Follows the main workspace rules in
  `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/AGENTS.md`
  and `Designing for Rec Access.md` there. Panel audit safeguards in
  the spec are non-negotiable (creation=panel order, scripted
  bounds/overlap checks, SVG from final coordinates, dead-control scan).
- Brand **Warrior Audio Labs**; slug `BlueStar600`.
- Build only on owner go-ahead; package plain-named
  `BlueStar600-mac-arm64.vcvplugin`, clean-install with SHA-256 check.
- Update `MemoryWrites.md` at every milestone.
