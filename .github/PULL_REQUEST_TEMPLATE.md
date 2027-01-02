## Summary

<!-- Briefly describe what this PR changes and why. -->

## Type of Change

- [ ] Bug fix
- [ ] New feature
- [ ] Documentation / Governance
- [ ] Build / CI / Packaging
- [ ] Refactor (no behavior change)
- [ ] Test coverage

## Checklist

- [ ] Changes are scoped strictly to this task (no unrelated edits or formatting churn).
- [ ] Built cleanly with MSVC `/W4` in **Release** (`HORIZON_ENABLE_FMOD=OFF`) — zero new warnings.
- [ ] Built cleanly in **Debug** (when modifying C++ code).
- [ ] `ctest --output-on-failure` passes on affected/all suites (paste summary below).
- [ ] OpenGL 3.3 Core compatibility and integrated-GPU performance preserved (if rendering changed).
- [ ] `C-ABI v4`, `.hscene v1/v2`, `.hreg v1/v2`, and `.hproj v1` compatibility preserved (or documented).
- [ ] No proprietary assets, FMOD SDK binaries, `build/`, `dist/`, `node_modules/`, or `editor_layout.ini` committed.
- [ ] Documentation (`README.md`, `BUILDING.md`, `docs/`, `documentation/`) updated if user-facing behavior changed.

## Verification Output

```text
<!-- Paste build / CTest / CLI verification results here. -->
```

## Screenshots (if UI or rendering changed)

<!-- Attach before/after screenshots where helpful. -->
