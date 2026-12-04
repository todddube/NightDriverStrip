import { useEffect, useContext, useRef } from "react";
import { createPortal } from "react-dom";
import { wsPrefix } from "../../../../espaddr";
import { StatsContext } from "../../../../context/statsContext";

const SCALE = 10;

// Live view of the matrix: the device streams raw RGB frames over /ws/frames. Each frame is
// drawn once when it arrives, into a matrix-sized buffer that is reused and then scaled up
// without smoothing. (This used to run a requestAnimationFrame loop that was recreated on every
// frame and allocated a new ImageData and canvas each tick, even with no new data.)
const PreviewDialog = ({ open, onClose }) => {
    const { matrixWidth, matrixHeight } = useContext(StatsContext);
    const canvasRef = useRef(null);

    // One socket per open dialog. Cleanup always closes it, including while it is still
    // connecting (closing only OPEN sockets left a connecting one streaming after the dialog
    // was gone). Reconnects wait 2 s instead of looping.
    useEffect(() => {
        if (!open || !matrixWidth || !matrixHeight) return;

        const frameCanvas = document.createElement("canvas");
        frameCanvas.width = matrixWidth;
        frameCanvas.height = matrixHeight;
        const frameCtx = frameCanvas.getContext("2d");
        const image = frameCtx.createImageData(matrixWidth, matrixHeight);
        image.data.fill(255);     // alpha stays 255; RGB is overwritten per frame

        const drawFrame = rgb => {
            const canvas = canvasRef.current;
            if (!canvas) return;
            const pixels = Math.min(rgb.length / 3, matrixWidth * matrixHeight);
            for (let p = 0, i = 0, o = 0; p < pixels; p++, i += 3, o += 4) {
                image.data[o] = rgb[i]; image.data[o + 1] = rgb[i + 1]; image.data[o + 2] = rgb[i + 2];
            }
            frameCtx.putImageData(image, 0, 0);
            const ctx = canvas.getContext("2d");
            ctx.imageSmoothingEnabled = false;
            ctx.drawImage(frameCanvas, 0, 0, canvas.width, canvas.height);
        };

        let disposed = false;
        let sock = null;
        let retry = null;

        const connect = () => {
            sock = new WebSocket(`${wsPrefix}/frames`);
            sock.binaryType = "arraybuffer";
            sock.onmessage = event => {
                try { drawFrame(new Uint8Array(event.data)); } catch { /* ignore a malformed frame */ }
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
    }, [open, matrixWidth, matrixHeight]);

    if (!open) return null;

    return createPortal(
        <div className="modal-overlay" onClick={onClose}>
            <div className="modal wide" role="dialog" aria-modal="true" aria-label="Frame preview" onClick={e => e.stopPropagation()}>
                <div className="modal-title">Frame Preview</div>
                <div className="modal-body preview-body">
                    <canvas ref={canvasRef} className="preview-canvas" width={matrixWidth * SCALE} height={matrixHeight * SCALE} />
                </div>
                <div className="modal-footer">
                    <button className="btn primary" onClick={onClose}>Close</button>
                </div>
            </div>
        </div>,
        document.body
    );
};

export default PreviewDialog;
