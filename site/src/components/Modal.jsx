import { useEffect, useId, useRef } from 'react';
import { createPortal } from 'react-dom';

// Open modals, topmost last, so Escape closes only the top one (e.g. the color picker over the
// settings dialog).
const openModals = [];

// Shared modal dialog. Renders into document.body through a portal (a transformed ancestor would
// otherwise trap position: fixed), and gives every dialog the same behavior: role="dialog" with
// aria-modal and a label, Escape and backdrop click close it, and focus moves into the dialog on
// open and back to where it was on close.
//
//   <Modal title="Stats Settings" onClose={close} footer={<button ...>Done</button>} size="narrow">
//       ...body...
//   </Modal>
const Modal = ({ title, onClose, footer, children, size, error }) => {
    const dialogRef = useRef(null);
    const titleId = useId();
    const onCloseRef = useRef(onClose);
    onCloseRef.current = onClose;

    useEffect(() => {
        const token = {};
        openModals.push(token);
        const previouslyFocused = document.activeElement;
        dialogRef.current?.focus();

        const onKey = e => {
            if (e.key === 'Escape' && openModals[openModals.length - 1] === token) {
                e.stopPropagation();
                onCloseRef.current?.();
            }
        };
        document.addEventListener('keydown', onKey);

        return () => {
            document.removeEventListener('keydown', onKey);
            openModals.splice(openModals.indexOf(token), 1);
            if (previouslyFocused && typeof previouslyFocused.focus === 'function')
                previouslyFocused.focus();
        };
    }, []);

    return createPortal(
        <div className="modal-overlay" onClick={() => onCloseRef.current?.()}>
            <div
                ref={dialogRef}
                className={`modal${size ? ` modal--${size}` : ''}`}
                role="dialog"
                aria-modal="true"
                aria-labelledby={titleId}
                tabIndex={-1}
                onClick={e => e.stopPropagation()}
            >
                <div className="modal-title" id={titleId}>{title}</div>
                <div className="modal-body">{children}</div>
                {error && <div className="modal-error" role="alert">{error}</div>}
                {footer && <div className="modal-footer">{footer}</div>}
            </div>
        </div>,
        document.body
    );
};

export default Modal;
