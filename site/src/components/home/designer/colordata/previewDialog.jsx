import { useState, useEffect, useContext } from "react";
import { wsPrefix } from "../../../../espaddr";
import { StatsContext } from "../../../../context/statsContext";
import Canvas from "../canvas";

const PreviewDialog = ({ open, onClose }) => {
    const { matrixWidth, matrixHeight } = useContext(StatsContext);
    const [frame, setFrame] = useState([]);

    // One socket per mounted dialog. Cleanup always closes it, including while it is still
    // connecting: closing only OPEN sockets used to leave a connecting one to open after the
    // dialog was gone and stream frames until reload. Reconnects wait 2 s instead of looping.
    useEffect(() => {
        let disposed = false;
        let sock = null;
        let retry = null;

        const connect = () => {
            sock = new WebSocket(`${wsPrefix}/frames`);
            sock.binaryType = "arraybuffer";
            sock.onmessage = event => {
                try { setFrame(new Uint8Array(event.data)); } catch { /* ignore a malformed frame */ }
            };
            sock.onclose = () => { if (!disposed) retry = setTimeout(connect, 2000); };
        };

        connect();
        return () => {
            disposed = true;
            clearTimeout(retry);
            sock.onmessage = null;
            sock.onclose = null;
            sock.close();
        };
    }, []);

    const draw = ctx => {
        if (frame.length > 0 && matrixWidth && matrixHeight) {
            const img = ctx.createImageData(matrixWidth, matrixHeight);
            let px = 0;
            for (let i = 0; i < frame.length; i += 3) {
                img.data[px] = frame[i]; img.data[px+1] = frame[i+1];
                img.data[px+2] = frame[i+2]; img.data[px+3] = 255;
                px += 4;
            }
            const tmp = document.createElement("canvas");
            tmp.width = matrixWidth; tmp.height = matrixHeight;
            tmp.getContext("2d").putImageData(img, 0, 0);
            ctx.drawImage(tmp, 0, 0);
        }
    };

    if (!open) return null;

    const scale = 10;
    return (
        <div className="modal-overlay" onClick={onClose}>
            <div className="modal wide" onClick={e => e.stopPropagation()}>
                <div className="modal-title">Frame Preview</div>
                <div className="modal-body" style={{textAlign:'center'}}>
                    <Canvas draw={draw} scale={scale} width={matrixWidth * scale} height={matrixHeight * scale} />
                </div>
                <div className="modal-footer">
                    <button className="btn primary" onClick={onClose}>Close</button>
                </div>
            </div>
        </div>
    );
};

export default PreviewDialog;
