/**
 * Binary Client Module for Streaming Frontend Framework
 * 
 * Ten moduł jest przesyłany przez LOAD_JS_MODULE po nawiązaniu połączenia WebSocket.
 * Zawiera implementację binarnego protokołu komunikacyjnego.
 * 
 * @version 1.1.0
 */

(function(global) {
    'use strict';

    // =========================================================================
    // Constants - Typy komunikatów i wartości (zgodnie z binary-protocol.md)
    // =========================================================================

    const MsgType = {
        HELLO: 0x01,
        LOAD_COMPONENT: 0x02,
        UPDATE_COMPONENT: 0x03,
        REMOVE_COMPONENT: 0x04,
        DATA_UPDATE: 0x05,
        EXECUTE_SCRIPT: 0x06,
        USER_ACTION: 0x07,
        ERROR: 0x08,
        LOAD_JS_MODULE: 0x09,
        BINARY_MODE_READY: 0x10
    };

    const ValueType = {
        NULL: 0x00,
        STRING: 0x01,
        INT32: 0x02,
        FLOAT64: 0x03,
        BOOL: 0x04,
        ARRAY: 0x05,
        MAP: 0x06,
        UINT32: 0x07
    };

    const UpdateField = {
        TEXT_CONTENT: 0x01,
        INNER_HTML: 0x02,
        STYLE: 0x03,
        CLASSES: 0x04,
        ATTRIBUTES: 0x05,
        DISABLED: 0x06,
        VALUE: 0x07,
        CHECKED: 0x08
    };

    // Action codes for USER_ACTION (zgodnie z binary-protocol.md)
    const ActionCode = {
        CLICK: 0x01,
        INPUT: 0x02,
        CHANGE: 0x03,
        FOCUS: 0x04,
        BLUR: 0x05,
        SUBMIT: 0x06,
        KEYDOWN: 0x07,
        KEYUP: 0x08
    };

    // Mapa string -> ActionCode dla wysyłania
    const ActionToCode = {
        'click': ActionCode.CLICK,
        'input': ActionCode.INPUT,
        'change': ActionCode.CHANGE,
        'focus': ActionCode.FOCUS,
        'blur': ActionCode.BLUR,
        'submit': ActionCode.SUBMIT,
        'keydown': ActionCode.KEYDOWN,
        'keyup': ActionCode.KEYUP
    };

    // Mapa ActionCode -> string dla odbierania
    const CodeToAction = {
        [ActionCode.CLICK]: 'click',
        [ActionCode.INPUT]: 'input',
        [ActionCode.CHANGE]: 'change',
        [ActionCode.FOCUS]: 'focus',
        [ActionCode.BLUR]: 'blur',
        [ActionCode.SUBMIT]: 'submit',
        [ActionCode.KEYDOWN]: 'keydown',
        [ActionCode.KEYUP]: 'keyup'
    };

    const ErrorCode = {
        INVALID_MESSAGE: 0x01,
        INVALID_TYPE: 0x02,
        INVALID_PAYLOAD: 0x03,
        COMPONENT_NOT_FOUND: 0x04,
        INVALID_COMPONENT: 0x05,
        UNAUTHORIZED: 0x06,
        RATE_LIMITED: 0x07,
        INTERNAL_ERROR: 0x08
    };

    // =========================================================================
    // BinaryReader - Parsowanie komunikatów binarnych
    // =========================================================================

    class BinaryReader {
        constructor(buffer) {
            this.buffer = buffer;
            this.view = new DataView(buffer);
            this.offset = 0;
        }

        readUint8() {
            return this.view.getUint8(this.offset++);
        }

        readUint16() {
            const val = this.view.getUint16(this.offset, false);
            this.offset += 2;
            return val;
        }

        readUint32() {
            const val = this.view.getUint32(this.offset, false);
            this.offset += 4;
            return val;
        }

        readInt32() {
            const val = this.view.getInt32(this.offset, false);
            this.offset += 4;
            return val;
        }

        readFloat64() {
            const val = this.view.getFloat64(this.offset, false);
            this.offset += 8;
            return val;
        }

        readString() {
            const len = this.readUint16();
            if (len === 0) return '';
            const str = new TextDecoder('utf-8').decode(
                new Uint8Array(this.buffer, this.offset, len)
            );
            this.offset += len;
            return str;
        }

        readStringArray() {
            const count = this.readUint16();
            const arr = [];
            for (let i = 0; i < count; i++) {
                arr.push(this.readString());
            }
            return arr;
        }

        readMap() {
            const count = this.readUint16();
            const map = {};
            for (let i = 0; i < count; i++) {
                const key = this.readString();
                const valueType = this.readUint8();
                map[key] = this.readValue(valueType);
            }
            return map;
        }

        // Specialized map reader for UPDATE_COMPONENT - keys are uint8 field codes
        readUpdateMap() {
            const count = this.readUint16();
            const map = {};
            for (let i = 0; i < count; i++) {
                const fieldCode = this.readUint8();
                const valueType = this.readUint8();
                map[fieldCode] = this.readValue(valueType);
            }
            return map;
        }

        readValue(type) {
            switch (type) {
                case ValueType.NULL:    return null;
                case ValueType.STRING:  return this.readString();
                case ValueType.INT32:   return this.readInt32();
                case ValueType.FLOAT64: return this.readFloat64();
                case ValueType.BOOL:    return this.readUint8() !== 0;
                case ValueType.ARRAY:   return this.readArray();
                case ValueType.MAP:     return this.readMap();
                case ValueType.UINT32:  return this.readUint32();
                default:
                    throw new Error(`Unknown value type: 0x${type.toString(16)}`);
            }
        }

        readArray() {
            const count = this.readUint16();
            const arr = [];
            for (let i = 0; i < count; i++) {
                const type = this.readUint8();
                arr.push(this.readValue(type));
            }
            return arr;
        }

        readHeader() {
            return {
                version: this.readUint8(),
                msgType: this.readUint8(),
                flags: this.readUint8(),
                reserved: this.readUint8(),
                payloadLen: this.readUint32()
            };
        }

        position() {
            return this.offset;
        }

        remaining() {
            return this.view.byteLength - this.offset;
        }

        atEnd() {
            return this.offset >= this.view.byteLength;
        }
    }

    // =========================================================================
    // BinaryWriter - Tworzenie komunikatów binarnych
    // =========================================================================

    class BinaryWriter {
        constructor(initialSize = 1024) {
            this.buffer = new ArrayBuffer(initialSize);
            this.view = new DataView(this.buffer);
            this.offset = 0;
            this.headerOffset = 0;  // Miejsce na nagłówek (wypełniane na końcu)
        }

        ensureCapacity(bytes) {
            if (this.offset + bytes > this.buffer.byteLength) {
                const newBuffer = new ArrayBuffer(this.buffer.byteLength * 2);
                new Uint8Array(newBuffer).set(new Uint8Array(this.buffer));
                this.buffer = newBuffer;
                this.view = new DataView(this.buffer);
            }
        }

        writeUint8(val) {
            this.ensureCapacity(1);
            this.view.setUint8(this.offset++, val);
        }

        writeUint16(val) {
            this.ensureCapacity(2);
            this.view.setUint16(this.offset, val, false);
            this.offset += 2;
        }

        writeUint32(val) {
            this.ensureCapacity(4);
            this.view.setUint32(this.offset, val, false);
            this.offset += 4;
        }

        writeInt32(val) {
            this.ensureCapacity(4);
            this.view.setInt32(this.offset, val, false);
            this.offset += 4;
        }

        writeFloat64(val) {
            this.ensureCapacity(8);
            this.view.setFloat64(this.offset, val, false);
            this.offset += 8;
        }

        writeString(str) {
            const encoder = new TextEncoder();
            const bytes = encoder.encode(str);
            this.writeUint16(bytes.length);
            this.ensureCapacity(bytes.length);
            new Uint8Array(this.buffer).set(bytes, this.offset);
            this.offset += bytes.length;
        }

        writeStringArray(arr) {
            this.writeUint16(arr.length);
            for (const str of arr) {
                this.writeString(str);
            }
        }

        writeMap(map) {
            const keys = Object.keys(map);
            this.writeUint16(keys.length);
            for (const key of keys) {
                this.writeString(key);
                this.writeValue(map[key]);
            }
        }

        writeValue(val) {
            if (val === null) {
                this.writeUint8(ValueType.NULL);
            } else if (typeof val === 'string') {
                this.writeUint8(ValueType.STRING);
                this.writeString(val);
            } else if (typeof val === 'number') {
                if (Number.isInteger(val)) {
                    if (val >= 0) {
                        this.writeUint8(ValueType.UINT32);
                        this.writeUint32(val);
                    } else {
                        this.writeUint8(ValueType.INT32);
                        this.writeInt32(val);
                    }
                } else {
                    this.writeUint8(ValueType.FLOAT64);
                    this.writeFloat64(val);
                }
            } else if (typeof val === 'boolean') {
                this.writeUint8(ValueType.BOOL);
                this.writeUint8(val ? 1 : 0);
            } else if (Array.isArray(val)) {
                this.writeUint8(ValueType.ARRAY);
                this.writeArray(val);
            } else if (typeof val === 'object') {
                this.writeUint8(ValueType.MAP);
                this.writeMap(val);
            } else {
                throw new Error(`Unsupported value type: ${typeof val}`);
            }
        }

        writeArray(arr) {
            this.writeUint16(arr.length);
            for (const item of arr) {
                this.writeValue(item);
            }
        }

        // Zapisuje nagłówek - wywoływane PO zapisaniu payload
        writeHeader(msgType, flags = 0) {
            const payloadLen = this.offset - 8;  // Odejmujemy 8 bajtów nagłówka
            this.view.setUint8(0, 0x01);         // version
            this.view.setUint8(1, msgType);
            this.view.setUint8(2, flags);
            this.view.setUint8(3, 0x00);         // reserved
            this.view.setUint32(4, payloadLen, false);
        }

        // Rozpoczyna wiadomość - rezerwuje miejsce na nagłówek
        startMessage(msgType, flags = 0) {
            this.headerOffset = this.offset;
            this.offset += 8;  // Rezerwuj 8 bajtów na nagłówek
            this.pendingMsgType = msgType;
            this.pendingFlags = flags;
        }

        // Kończy wiadomość - wypełnia nagłówek
        endMessage() {
            const payloadLen = this.offset - this.headerOffset - 8;
            this.view.setUint8(this.headerOffset, 0x01);
            this.view.setUint8(this.headerOffset + 1, this.pendingMsgType);
            this.view.setUint8(this.headerOffset + 2, this.pendingFlags);
            this.view.setUint8(this.headerOffset + 3, 0x00);
            this.view.setUint32(this.headerOffset + 4, payloadLen, false);
        }

        getBuffer() {
            return this.buffer.slice(0, this.offset);
        }

        reset() {
            this.offset = 0;
        }
    }

    // =========================================================================
    // ComponentRenderer - Renderowanie komponentów z danych binarnych
    // =========================================================================

    class ComponentRenderer {
        constructor(rootElement) {
            this.root = rootElement;
            this.components = new Map();
            this.dataBindings = [];  // Maps data_id (uint16) -> element_id
        }

        renderComponent(reader, payloadLen) {
            const id = reader.readString();
            const tag = reader.readString();
            const parentId = reader.readString();
            const classes = reader.readStringArray();
            const textContent = reader.readString();
            const innerHtml = reader.readString();
            const style = reader.readString();
            const attributes = reader.readMap();
            const events = reader.readStringArray();

            const element = document.createElement(tag);
            element.id = id;

            if (classes.length > 0) {
                element.className = classes.join(' ');
            }

            if (innerHtml) {
                element.innerHTML = innerHtml;
            } else if (textContent) {
                element.textContent = textContent;
            }

            if (style) {
                element.style.cssText = style;
            }

            for (const [key, value] of Object.entries(attributes)) {
                if (value !== null) {
                    element.setAttribute(key, String(value));
                }
            }

            element.dataset.events = events.join(',');

            const parent = parentId ? document.getElementById(parentId) : this.root;
            if (parent) {
                parent.appendChild(element);
                this.components.set(id, element);
                console.log(`[ComponentRenderer] Loaded component: ${id} (${tag})`);
                
                // Register data-id binding if present
                if (attributes['data-id'] !== undefined) {
                    this.registerDataBinding(id, attributes['data-id']);
                }
            } else {
                console.warn(`[ComponentRenderer] Parent not found: ${parentId} for component ${id}`);
            }

            return { id, element, attributes };
        }

        registerDataBinding(elementId, dataId) {
            if (dataId !== undefined && dataId !== null) {
                const numericId = parseInt(dataId, 10);
                if (!isNaN(numericId)) {
                    this.dataBindings[numericId] = elementId;
                    console.log(`[ComponentRenderer] Registered data binding: data_id=${numericId} -> element="${elementId}"`);
                }
            }
        }

        updateComponent(reader, payloadLen) {
            const id = reader.readString();
            const updates = reader.readUpdateMap();

            const element = document.getElementById(id);
            if (!element) {
                console.warn(`[ComponentRenderer] Component not found: ${id}`);
                return null;
            }

            for (const [fieldCode, value] of Object.entries(updates)) {
                const code = parseInt(fieldCode);
                this.applyFieldUpdate(element, code, value);
            }

            console.log(`[ComponentRenderer] Updated component: ${id}`, updates);
            return { id, element };
        }

        applyFieldUpdate(element, fieldCode, value) {
            switch (fieldCode) {
                case UpdateField.TEXT_CONTENT:
                    element.textContent = value || '';
                    break;
                case UpdateField.INNER_HTML:
                    element.innerHTML = value || '';
                    break;
                case UpdateField.STYLE:
                    element.style.cssText = value || '';
                    break;
                case UpdateField.CLASSES:
                    if (Array.isArray(value)) {
                        element.className = value.join(' ');
                    } else {
                        element.className = value || '';
                    }
                    break;
                case UpdateField.ATTRIBUTES:
                    if (typeof value === 'object') {
                        for (const [k, v] of Object.entries(value)) {
                            if (v === null) {
                                element.removeAttribute(k);
                            } else {
                                element.setAttribute(k, String(v));
                            }
                        }
                    }
                    break;
                case UpdateField.DISABLED:
                    element.disabled = Boolean(value);
                    break;
                case UpdateField.VALUE:
                    element.value = value || '';
                    break;
                case UpdateField.CHECKED:
                    element.checked = Boolean(value);
                    break;
                default:
                    console.warn(`[ComponentRenderer] Unknown field code: ${fieldCode}`);
            }
        }

        removeComponent(reader, payloadLen) {
            const id = reader.readString();
            const element = document.getElementById(id);
            if (element) {
                element.remove();
                this.components.delete(id);
                console.log(`[ComponentRenderer] Removed component: ${id}`);
            } else {
                console.warn(`[ComponentRenderer] Component not found for removal: ${id}`);
            }
            return { id };
        }

        getElement(id) {
            return this.components.get(id) || document.getElementById(id);
        }

        clear() {
            this.root.innerHTML = '';
            this.components.clear();
        }
    }

    // =========================================================================
    // BinaryProtocol - Główna obsługa protokołu binarnego
    // =========================================================================

    class BinaryProtocol {
        constructor(ws, rootElement) {
            this.ws = ws;
            this.renderer = new ComponentRenderer(rootElement);
            this.data = new Map();
            this.handlers = new Map();
            this.ws.onmessage = this.onMessage.bind(this);
        }

        onMessage(event) {
            if (!(event.data instanceof ArrayBuffer)) {
                console.warn('[BinaryProtocol] Received non-binary message, ignoring');
                return;
            }

            const buffer = event.data;
            const reader = new BinaryReader(buffer);

            try {
                const header = reader.readHeader();
                console.log(`[BinaryProtocol] Received message: type=0x${header.msgType.toString(16)}, len=${header.payloadLen}`);
                this.handleMessage(header, reader);
            } catch (e) {
                console.error('[BinaryProtocol] Error processing message:', e);
                this.sendError(ErrorCode.INVALID_MESSAGE, e.message);
            }
        }

        handleMessage(header, reader) {
            if (this.handlers.has(header.msgType)) {
                this.handlers.get(header.msgType)(reader, header.payloadLen);
                return;
            }

            switch (header.msgType) {
                case MsgType.LOAD_COMPONENT:
                    this.renderer.renderComponent(reader, header.payloadLen);
                    break;
                case MsgType.UPDATE_COMPONENT:
                    this.renderer.updateComponent(reader, header.payloadLen);
                    break;
                case MsgType.REMOVE_COMPONENT:
                    this.renderer.removeComponent(reader, header.payloadLen);
                    break;
                case MsgType.DATA_UPDATE:
                    this.handleDataUpdate(reader);
                    break;
                case MsgType.EXECUTE_SCRIPT:
                    this.handleExecuteScript(reader);
                    break;
                case MsgType.ERROR:
                    this.handleError(reader);
                    break;
                default:
                    console.warn(`[BinaryProtocol] Unknown message type: 0x${header.msgType.toString(16)}`);
            }
        }

        handleDataUpdate(reader) {
            const dataId = reader.readUint16();
            const valueType = reader.readUint8();
            const value = reader.readValue(valueType);
            
            this.data.set(dataId, value);
            console.log(`[BinaryProtocol] Data update: data_id=${dataId} =`, value);
            
            const elementId = this.renderer.dataBindings[dataId];
            if (elementId) {
                const element = document.getElementById(elementId);
                if (element) {
                    element.textContent = value;
                    console.log(`[BinaryProtocol] Updated element "${elementId}" with value ${value}`);
                }
            }
            
            window.dispatchEvent(new CustomEvent('dataupdate', { detail: { dataId, value } }));
        }

        handleExecuteScript(reader) {
            const script = reader.readString();
            console.log('[BinaryProtocol] Executing script');
            try {
                new Function(script)();
            } catch (e) {
                console.error('[BinaryProtocol] Script execution error:', e);
            }
        }

        handleError(reader) {
            const code = reader.readUint16();
            const message = reader.readString();
            console.error(`[BinaryProtocol] Server error ${code}: ${message}`);
            window.dispatchEvent(new CustomEvent('servererror', { detail: { code, message } }));
        }

        sendBinaryReady() {
            const writer = new BinaryWriter(8);
            writer.startMessage(MsgType.BINARY_MODE_READY);
            writer.endMessage();
            this.ws.send(writer.getBuffer());
            console.log('[BinaryProtocol] Sent BINARY_MODE_READY');
        }

        sendUserAction(componentId, action, data = {}) {
            const actionCode = ActionToCode[action];
            if (actionCode === undefined) {
                console.error(`[BinaryProtocol] Unknown action: ${action}`);
                return;
            }
            
            const writer = new BinaryWriter(512);
            writer.startMessage(MsgType.USER_ACTION);
            writer.writeString(componentId);
            writer.writeUint8(actionCode);  // ActionCode jako uint8 zamiast string
            writer.writeMap(data);
            writer.endMessage();
            this.ws.send(writer.getBuffer());
            console.log(`[BinaryProtocol] Sent USER_ACTION: ${componentId} -> ${action} (0x${actionCode.toString(16)})`);
        }

        sendError(code, message) {
            const writer = new BinaryWriter(256);
            writer.startMessage(MsgType.ERROR);
            writer.writeUint16(code);
            writer.writeString(message);
            writer.endMessage();
            this.ws.send(writer.getBuffer());
        }

        setupEventDelegation() {
            // Mapa konfiguracji eventów: eventType -> dodatkowe dane
            const eventConfigs = [
                {
                    type: 'click',
                    getData: (e) => ({ shiftKey: e.shiftKey, ctrlKey: e.ctrlKey, altKey: e.altKey })
                },
                {
                    type: 'input',
                    getData: (e) => ({ value: e.target.value })
                },
                {
                    type: 'change',
                    getData: (e) => {
                        const data = { value: e.target.value };
                        if (e.target.type === 'checkbox') {
                            data.checked = e.target.checked;
                        }
                        return data;
                    }
                },
                {
                    type: 'submit',
                    preventDefault: true,
                    getData: () => ({})
                },
                {
                    type: 'keydown',
                    getData: (e) => ({
                        key: e.key,
                        code: e.code,
                        shiftKey: e.shiftKey,
                        ctrlKey: e.ctrlKey,
                        altKey: e.altKey
                    })
                },
                {
                    type: 'keyup',
                    getData: (e) => ({ key: e.key, code: e.code })
                }
            ];

            // Rejestracja wszystkich eventów w pętli
            for (const config of eventConfigs) {
                document.addEventListener(config.type, (e) => {
                    const target = e.target;
                    if (target.id && target.dataset.events?.includes(config.type)) {
                        if (config.preventDefault) {
                            e.preventDefault();
                        }
                        this.sendUserAction(target.id, config.type, config.getData(e));
                    }
                });
            }

            console.log('[BinaryProtocol] Event delegation setup complete');
        }

        on(msgType, handler) {
            this.handlers.set(msgType, handler);
        }

        off(msgType) {
            this.handlers.delete(msgType);
        }

        getData(key) {
            return this.data.get(key);
        }

        hasData(key) {
            return this.data.has(key);
        }
    }

    // =========================================================================
    // Export to global scope (dla eval w LOAD_JS_MODULE)
    // =========================================================================

    global.BinaryReader = BinaryReader;
    global.BinaryWriter = BinaryWriter;
    global.ComponentRenderer = ComponentRenderer;
    global.BinaryProtocol = BinaryProtocol;
    global.MsgType = MsgType;
    global.ValueType = ValueType;
    global.UpdateField = UpdateField;
    global.ErrorCode = ErrorCode;
    global.ActionCode = ActionCode;
    global.ActionToCode = ActionToCode;
    global.CodeToAction = CodeToAction;

    console.log('[BinaryClient] Module loaded, classes available in global scope');

})(typeof window !== 'undefined' ? window : global);