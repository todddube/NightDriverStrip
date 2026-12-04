import { useState, useEffect, useContext } from "react";
import Icon from "../../../Icon";
import { EffectsContext } from "../../../../context/effectsContext";
import { msToTimeDisp } from "../../../../util/time";

const Countdown = ({ label }) => {
    const { remainingUntil, pinnedEffect, sync } = useContext(EffectsContext);
    const [timeRemaining, setTimeRemaining] = useState(0);

    // Counts down to remainingUntil. At zero it asks the device for the new state, at most once a
    // second: it used to sync once and then stop for good if the device answered "0 ms left".
    useEffect(() => {
        if (pinnedEffect || remainingUntil === null) return;
        let lastSync = 0;
        const tick = () => {
            const left = Math.max(remainingUntil - Date.now(), 0);
            setTimeRemaining(left);
            if (left <= 100 && Date.now() - lastSync > 1000) { lastSync = Date.now(); sync(); }
        };
        tick();
        const id = setInterval(tick, 500);
        return () => clearInterval(id);
    }, [pinnedEffect, remainingUntil, sync]);

    return (
        <div className="countdown">
            <span>{label}:</span>
            <span>
                {pinnedEffect
                    ? <Icon name="infinity" size={18} />
                    : msToTimeDisp(timeRemaining)
                }
            </span>
        </div>
    );
};

export default Countdown;
