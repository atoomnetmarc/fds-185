# Development Lifecycle

## Workflow

This project is a hobby-grade firmware. It does not use a heavy process. The workflow keeps documentation in sync with code without ceremony.

```mermaid
flowchart TD
    A["Feature Idea"]

    subgraph code["Implementation"]
        D["[1] Implement the change"]
        E["[2] Format check (clang-format -i)"]
        F["[3] Native tests (pio run -e native -t exec)"]
        G["[4] Compile firmware (pio run)"]
        H["[5] Flash & hardware validation"]
        D --> E --> F --> G --> H
    end

    subgraph completion["Completion"]
        I["[6] Update CONTEXT.md + ARCHITECTURE.md if structure changed"]
        J["[7] Run tools/bump-version.sh"]
        I --> J
    end

    A --> D
    H --> I
```

### Architecture Sync Rule

Before and after every coding session, verify that [`ARCHITECTURE.md`](ARCHITECTURE.md) and [`CONTEXT.md`](../CONTEXT.md) match the code. Update them as needed.

- **ARCHITECTURE.md** - current module structure, data flows, communication patterns
- **CONTEXT.md** - domain concepts, module inventory

## Quick Reference

| Step | Document / Action   | Output                                                   |
| ---- | ------------------- | -------------------------------------------------------- |
| 1    | Implement           | Source files in `src/` + headers in `include/`           |
| 2    | Format              | `clang-format -i` clean                                  |
| 3    | Native tests        | `pio run -e native -t exec` passes                       |
| 4    | Compile             | `pio run -e lolin_s2_mini-serial` succeeds               |
| 5    | Hardware validation | Manual check on the target board                         |
| 6    | Docs sync           | `CONTEXT.md` + `ARCHITECTURE.md` up to date              |
| 7    | Version             | `tools/bump-version.sh` keeps the YYYY.MM prefix current |

## Environments

| Environment                    | Purpose                                            |
| ------------------------------ | -------------------------------------------------- |
| `lolin_s2_mini-serial`         | Debug firmware, serial flashing with `esptool`     |
| `lolin_s2_mini-serial-release` | Optimized firmware, serial flashing with `esptool` |
| `native`                       | Host-side tests for pure modules                   |

## Update Paths

- **Serial**: `pio run -e lolin_s2_mini-serial -t upload` uses `esptool`.
- **Web**: Upload a `.bin` through the Firmware tab. The device reboots after a successful upload.

## First Boot

A fresh device has no WiFi network and no device password. Start the config AP with a long press on the BOOT button or the `portal on` CLI command. The AP password is printed to serial and shown on the status page. Set a device password with `config password <pass>` or the web "Generate new password" button.
