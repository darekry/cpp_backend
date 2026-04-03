/**
 * Binary Client Module for Streaming Frontend Framework
 * 
 * Ten moduł jest przesyłany przez LOAD_JS_MODULE po nawiązaniu połączenia WebSocket.
 * Zawiera implementację binarnego protokołu komunikacyjnego.
 * 
 * @version 1.2.0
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
        LOAD_THEME: 0x0A,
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
        UINT32: 0x07,
        COLOR: 0x08,
        DIMENSION: 0x09
    };

    const UpdateField = {
        TEXT_CONTENT: 0x01,
        INNER_HTML: 0x02,
        STYLE: 0x03,
        CLASSES: 0x04,
        ATTRIBUTES: 0x05,
        DISABLED: 0x06,
        VALUE: 0x07,
        CHECKED: 0x08,
        INDETERMINATE: 0x09,
        OPTIONS: 0x0A,
        SELECTED_INDEX: 0x0B,
        SELECTED_VALUE: 0x0C,
        MIN: 0x0D,
        MAX: 0x0E,
        STEP: 0x0F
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
            this.numericIdMap = new Map();  // Maps string_id -> numeric_id (uint32)
        }

        renderComponent(reader, payloadLen) {
            const id = reader.readString();
            const numericId = reader.readUint32();  // v1.4: numeric_id for fast routing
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
                
                // Register numeric_id mapping (v1.4)
                if (numericId > 0) {
                    this.numericIdMap.set(id, numericId);
                    console.log(`[ComponentRenderer] Loaded component: ${id} (${tag}) numeric_id=${numericId}`);
                } else {
                    console.log(`[ComponentRenderer] Loaded component: ${id} (${tag})`);
                }
                
                // Register data-id binding if present
                if (attributes['data-id'] !== undefined) {
                    this.registerDataBinding(id, attributes['data-id']);
                }
            } else {
                console.warn(`[ComponentRenderer] Parent not found: ${parentId} for component ${id}`);
            }

            return { id, element, attributes, numericId };
        }

        registerDataBinding(elementId, dataId) {
            if (dataId !== undefined && dataId !== null) {
                const numericId = parseInt(dataId, 10);
                if (!isNaN(numericId)) {
                    if (!this.dataBindings[numericId]) {
                        this.dataBindings[numericId] = [];
                    }
                    this.dataBindings[numericId].push(elementId);
                    console.log(`[ComponentRenderer] Registered data binding: data_id=${numericId} -> element="${elementId}"`);
                }
            }
        }

        updateComponent(reader, payloadLen) {
            // v1.5: numeric_id instead of string id
            const numericId = reader.readUint32();
            const updates = reader.readUpdateMap();

            // Find element by numeric_id
            const id = this.findElementByNumericId(numericId);
            if (!id) {
                console.warn(`[ComponentRenderer] Component not found for numeric_id: ${numericId}`);
                return null;
            }

            const element = document.getElementById(id);
            if (!element) {
                console.warn(`[ComponentRenderer] Element not found: ${id}`);
                return null;
            }

            for (const [fieldCode, value] of Object.entries(updates)) {
                const code = parseInt(fieldCode);
                this.applyFieldUpdate(element, code, value);
            }

            console.log(`[ComponentRenderer] Updated component: ${id} (numeric_id=${numericId})`, updates);
            return { id, element, numericId };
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
                    if (element.type === 'checkbox' || element.type === 'radio') {
                        element.checked = Boolean(value);
                    }
                    break;
                case UpdateField.INDETERMINATE:
                    if (element.type === 'checkbox') {
                        element.indeterminate = Boolean(value);
                    }
                    break;
                case UpdateField.OPTIONS:
                    if (element.tagName === 'SELECT') {
                        this.updateSelectOptions(element, value);
                    }
                    break;
                case UpdateField.SELECTED_INDEX:
                    if (element.tagName === 'SELECT') {
                        element.selectedIndex = value;
                    }
                    break;
                case UpdateField.SELECTED_VALUE:
                    if (element.tagName === 'SELECT') {
                        element.value = value;
                    }
                    break;
                case UpdateField.MIN:
                    if (element.type === 'range' || element.type === 'number') {
                        element.min = String(value);
                    }
                    break;
                case UpdateField.MAX:
                    if (element.type === 'range' || element.type === 'number') {
                        element.max = String(value);
                    }
                    break;
                case UpdateField.STEP:
                    if (element.type === 'range' || element.type === 'number') {
                        element.step = String(value);
                    }
                    break;
                default:
                    console.warn(`[ComponentRenderer] Unknown field code: ${fieldCode}`);
            }
        }

        updateSelectOptions(selectElement, options) {
            // Clear existing options
            selectElement.innerHTML = '';

            // Add new options
            if (Array.isArray(options)) {
                options.forEach(opt => {
                    const option = document.createElement('option');
                    // Handle both object and string options
                    if (typeof opt === 'object') {
                        option.value = opt.value || '';
                        option.textContent = opt.text || '';
                        option.selected = opt.selected || false;
                        option.disabled = opt.disabled || false;
                    } else {
                        option.value = opt;
                        option.textContent = opt;
                    }
                    selectElement.appendChild(option);
                });
            }
            console.log(`[ComponentRenderer] Updated options for select: ${selectElement.id}`);
        }

        removeComponent(reader, payloadLen) {
            // v1.5: numeric_id instead of string id
            const numericId = reader.readUint32();
            
            // Find element by numeric_id
            const id = this.findElementByNumericId(numericId);
            if (!id) {
                console.warn(`[ComponentRenderer] Component not found for removal, numeric_id: ${numericId}`);
                return { id: null, numericId };
            }
            
            const element = document.getElementById(id);
            if (element) {
                element.remove();
                this.components.delete(id);
                this.numericIdMap.delete(id);
                console.log(`[ComponentRenderer] Removed component: ${id} (numeric_id=${numericId})`);
            } else {
                console.warn(`[ComponentRenderer] Element not found for removal: ${id}`);
            }
            return { id, numericId };
        }

        // Find element ID by numeric_id (v1.5)
        findElementByNumericId(numericId) {
            for (const [id, numId] of this.numericIdMap.entries()) {
                if (numId === numericId) {
                    return id;
                }
            }
            return null;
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
                case MsgType.LOAD_THEME:
                    this.handleLoadTheme(reader);
                    break;
                case MsgType.ERROR:
                    this.handleError(reader);
                    break;
                default:
                    console.warn(`[BinaryProtocol] Unknown message type: 0x${header.msgType.toString(16)}`);
            }
        }

        handleLoadTheme(reader) {
            const themeId = reader.readString();
            const varsCount = reader.readUint16();

            console.log(`[BinaryProtocol] Loading theme: ${themeId} with ${varsCount} variables`);

            for (let i = 0; i < varsCount; i++) {
                const name = reader.readString();
                const valueType = reader.readUint8();
                const value = this.readCSSValue(reader, valueType);
                document.documentElement.style.setProperty(`--${name}`, value);
            }

            // Optional CSS rules
            if (!reader.atEnd()) {
                const rulesCount = reader.readUint16();
                for (let i = 0; i < rulesCount; i++) {
                    const selector = reader.readString();
                    const declarations = reader.readString();
                    this.injectStyleRule(selector, declarations);
                }
            }

            console.log(`[BinaryProtocol] Theme ${themeId} applied`);
            window.dispatchEvent(new CustomEvent('themechange', { detail: { themeId } }));
        }

        readCSSValue(reader, valueType) {
            // COLOR (0x08) and DIMENSION (0x09) are serialized as strings
            if (valueType === ValueType.COLOR || valueType === ValueType.DIMENSION) {
                return reader.readString();
            }
            // Fallback to standard value types
            return reader.readValue(valueType);
        }

        injectStyleRule(selector, declarations) {
            const style = document.createElement('style');
            style.textContent = `${selector} { ${declarations} }`;
            document.head.appendChild(style);
            console.log(`[BinaryProtocol] Injected style: ${selector}`);
        }

        handleDataUpdate(reader) {
            const dataId = reader.readUint16();
            const valueType = reader.readUint8();
            const value = reader.readValue(valueType);
            
            this.data.set(dataId, value);
            console.log(`[BinaryProtocol] Data update: data_id=${dataId} =`, value);
            
            const elementIds = this.renderer.dataBindings[dataId];
            if (elementIds && Array.isArray(elementIds)) {
                for (const elementId of elementIds) {
                    const element = document.getElementById(elementId);
                    if (element) {
                        this.updateElementValue(element, value);
                        console.log(`[BinaryProtocol] Updated element "${elementId}" with value`, value);
                    }
                }
            }
            
            window.dispatchEvent(new CustomEvent('dataupdate', { detail: { dataId, value } }));
        }
        
        // Aktualizuje element HTML na podstawie jego typu
        updateElementValue(element, value) {
            const tag = element.tagName;
            const type = element.type;
            
            // Input elements
            if (tag === 'INPUT') {
                if (type === 'checkbox' || type === 'radio') {
                    element.checked = Boolean(value);
                } else if (type === 'range' || type === 'number') {
                    element.value = value;
                } else {
                    element.value = value;
                }
            }
            // Select
            else if (tag === 'SELECT') {
                if (typeof value === 'number') {
                    element.selectedIndex = value;
                } else {
                    element.value = value;
                }
            }
            // Progress bar
            else if (tag === 'PROGRESS') {
                element.value = value;
            }
            // Text elements (div, span, p, button, etc.)
            else {
                element.textContent = value;
            }
        }
        
        // Aktualizuje lokalny data binding przy zmianie usera
        updateLocalDataBinding(element, value) {
            const dataId = element.dataset?.id;
            if (dataId !== undefined) {
                const numericId = parseInt(dataId, 10);
                if (!isNaN(numericId)) {
                    this.data.set(numericId, value);
                    console.log(`[BinaryProtocol] Local data binding updated: data_id=${numericId} =`, value);
                }
            }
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
            
            // Get numeric_id from map (v1.4)
            const numericId = this.renderer.numericIdMap.get(componentId) || 0;
            
            const writer = new BinaryWriter(512);
            writer.startMessage(MsgType.USER_ACTION);
            
            // v1.4 optimization: send only numeric_id if available
            if (numericId > 0) {
                // Fast path: only numeric_id, no string ID needed
                writer.writeUint32(numericId);
                console.log(`[BinaryProtocol] Sent USER_ACTION: numeric_id=${numericId} -> ${action} (0x${actionCode.toString(16)})`);
            } else {
                // Fallback: send string ID + numeric_id=0
                writer.writeString(componentId);
                writer.writeUint32(0);  // numeric_id = 0 means use string ID
                console.log(`[BinaryProtocol] Sent USER_ACTION: ${componentId} -> ${action} (0x${actionCode.toString(16)})`);
            }
            
            writer.writeUint8(actionCode);  // ActionCode jako uint8 zamiast string
            writer.writeMap(data);
            writer.endMessage();
            this.ws.send(writer.getBuffer());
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
                    getData: (e) => {
                        const target = e.target;
                        const data = {};
                        
                        // Range/number - wartość numeryczna jako FLOAT64
                        if (target.type === 'range' || target.type === 'number') {
                            const numValue = parseFloat(target.value);
                            if (!isNaN(numValue)) {
                                data.value = numValue;  // FLOAT64
                            } else {
                                data.value = target.value;  // Fallback string
                            }
                        } else {
                            // Text input - string
                            data.value = target.value;
                        }
                        
                        // Aktualizuj lokalny data binding jeśli element ma data-id
                        this.updateLocalDataBinding(target, data.value);
                        
                        return data;
                    }
                },
                {
                    type: 'change',
                    getData: (e) => {
                        const target = e.target;
                        const data = {};
                        
                        // Checkbox - BOOL
                        if (target.type === 'checkbox') {
                            data.checked = target.checked;  // BOOL
                            data.indeterminate = target.indeterminate;
                            data.value = target.checked;  // BOOL dla value
                        }
                        // Radio button - BOOL
                        else if (target.type === 'radio') {
                            data.checked = target.checked;
                            data.value = target.value;  // String (value attr)
                        }
                        // Select - selectedIndex jako INT32, value jako string
                        else if (target.tagName === 'SELECT') {
                            data.selectedIndex = target.selectedIndex;  // INT32
                            data.value = target.value;  // String (option value)
                            if (target.selectedOptions.length > 0) {
                                data.selectedText = target.selectedOptions[0].text;
                            }
                        }
                        // Range/number - FLOAT64
                        else if (target.type === 'range' || target.type === 'number') {
                            const numValue = parseFloat(target.value);
                            if (!isNaN(numValue)) {
                                data.value = numValue;  // FLOAT64
                            } else {
                                data.value = target.value;  // Fallback string
                            }
                        }
                        // Default - string
                        else {
                            data.value = target.value;
                        }
                        
                        // Aktualizuj lokalny data binding jeśli element ma data-id
                        this.updateLocalDataBinding(target, data.value);
                        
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