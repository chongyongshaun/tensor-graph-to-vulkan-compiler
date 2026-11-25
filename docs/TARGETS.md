# Target profiles

A target profile is the only place a schedule is allowed to learn about hardware. It is a
JSON document described by [schemas/target-profile-v1.json](../schemas/target-profile-v1.json)
and parsed by `tgvc::parseTargetProfile` in [include/TGVC/Target/Profile.h](../include/TGVC/Target/Profile.h).

The rule behind the schema is that a scheduler may depend on a device's *capabilities*, never
on its identity. Nothing in a profile names a manufacturer, an architecture codename, or an
unreleased product: these are the public constraints any Vulkan compute device can report.

## Fields

| Field | Meaning | Rule |
|---|---|---|
| `schema_version` | Version of the profile format | Must equal `1.0.0`; another version is refused, not guessed at |
| `name` | The profile's own name | Non-empty, no vendor named in it |
| `notes` | Where the numbers came from | Optional, free text |
| `limits.max_workgroup_invocations` | Total invocations per workgroup | 1–1024 |
| `limits.max_workgroup_size` | Per-axis workgroup size | Three integers, each 1–1024 |
| `limits.max_local_memory_bytes` | Shared memory per workgroup | 1 KiB–1 MiB, and a power of two |
| `limits.max_storage_buffer_range` | Largest storage binding | 1 KiB–4 GiB |
| `subgroup.supported` | Whether subgroup operations exist | A schedule must still work when false |
| `subgroup.min_size` / `max_size` | Subgroup width range | 0 when unsupported; otherwise `max_size` is a power of two ≥ `min_size` |
| `vectorization.preferred_width` | Widest vector the code generator prefers | One of 1, 2, 4, 8, 16 |
| `costs.dispatch_overhead_micros` | Fixed cost per dispatch | ≥ 0 |
| `costs.bytes_per_microsecond` | Memory throughput estimate | ≥ 0 |
| `costs.invocation_micros` | Cost per invocation | ≥ 0 |

`vectorization` is optional and defaults to a scalar preference.

## Version policy

The schema is versioned and readers are strict in one direction only:

- **Readers** accept the major version they implement (`1.0.0` here) and refuse anything else
  with a message naming the version they support.
- **Writers** may add fields only by publishing a new schema version. Unknown fields in a
  `1.0.0` document are rejected rather than ignored, because silently ignoring a field a
  scheduler was supposed to honour is worse than refusing the file.

That is the trade-off: strictness today costs one schema bump tomorrow, and buys the
guarantee that a schedule was chosen against every constraint the profile declared.

## Validation

Parsing is done in the C++ model rather than with a JSON-Schema library, so the diagnostics
can name the field and the reason:

| Broken profile | Message |
|---|---|
| section removed | `costs: missing required field` |
| local memory `20000` | `limits.max_local_memory_bytes: must be a power of two` |
| invocations `4096` | `limits.max_workgroup_invocations: must be between 1 and 1024` |
| width `3` | `vectorization.preferred_width: must be one of 1, 2, 4, 8 or 16` |
| negative cost | `costs.dispatch_overhead_micros: must not be negative` |
| new field | `vendor: unknown field; the profile is versioned, so new fields need a new schema version` |

Errors from `loadTargetProfile` are prefixed with the path, so a bad fixture says which file
broke.

## Fictional profiles

[targets/fictional-generic-v1.json](../targets/fictional-generic-v1.json) is the reference
example. Its numbers describe a generic Vulkan device and are invented on purpose: a profile
used in tests must be reproducible by anyone reading the repository, and a measurement from
this machine is neither reproducible nor a safe thing to publish.

Adding a profile means:

1. Copy the fictional one and change the numbers.
2. Keep the `notes` field honest about where they came from.
3. Run `ctest -R '^target\.'` — a profile that breaks a rule fails with the field name.

## What a profile is not

A profile does not carry a device name, a driver version, a vendor ID, a memory heap layout,
or a clock speed. Those belong to a *device* record produced by a capability query (TF-043),
which is data about one machine rather than the portable constraints a schedule is compiled
against.
