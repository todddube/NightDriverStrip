// How a request names an effect. The firmware gives each effect an "id" (since Dec 2026) that stays
// the same when the list is reordered, so it is preferred: an index can change under the UI when
// another tab reorders, and would then act on a different effect. The index is the fallback for
// older firmware (no id in GET /effects). Returns undefined when neither is given (device settings).
export const effectTarget = (id, index, indexParam = 'effectIndex') =>
    id !== undefined ? { effectId: id }
        : index !== undefined ? { [indexParam]: index }
        : undefined;
