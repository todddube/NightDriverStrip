// Formats a duration for display, e.g. "1hr 5mins 03s", "2mins", "45s".
// Units that are zero are left out (except seconds when nothing else is shown), and each
// unit is pluralized by its own value (it used to use the total minutes: "1hr 1mins").
const msToTimeDisp = (millis, showMs = false) => {
    if (millis < 1000 && showMs)
        return `${millis}ms`;

    const totalSeconds = Math.floor(Math.max(millis, 0) / 1000);
    const hours   = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor(totalSeconds / 60) % 60;
    const seconds = totalSeconds % 60;

    const parts = [];
    if (hours > 0)
        parts.push(`${hours}${hours === 1 ? 'hr' : 'hrs'}`);
    if (minutes > 0)
        parts.push(`${minutes}${minutes === 1 ? 'min' : 'mins'}`);
    if (seconds > 0 || parts.length === 0)
        parts.push(`${String(seconds).padStart(2, '0')}s`);
    return parts.join(' ');
};

export { msToTimeDisp };
