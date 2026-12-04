// Form-encodes device API parameters. undefined/null are skipped so optional fields are omitted.
// Arrays are sent as JSON ("[1,2,3]"): the firmware parses array settings (e.g. palettes) as JSON,
// and URLSearchParams would otherwise join them as "1,2,3".
export const toForm = params => new URLSearchParams(
    Object.entries(params)
        .filter(([, v]) => v !== undefined && v !== null)
        .map(([k, v]) => [k, Array.isArray(v) ? JSON.stringify(v) : String(v)]));
