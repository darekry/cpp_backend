#!/usr/bin/env python3
"""
Benchmark dla Streaming Frontend Framework

Testuje wydajność serwera WebSocket:
- Ile równoległych sesji można obsłużyć?
- Ile requestów echo na sekundę?

Użycie:
    python benchmark.py [--host HOST] [--port PORT] [--clients N] [--requests N] [--ramp-up]
"""

import asyncio
import struct
import time
import json
import argparse
from dataclasses import dataclass, field
from typing import Optional
from statistics import mean, median, stdev


# =============================================================================
# Stałe protokołu (zgodnie z binary-protocol.md)
# =============================================================================

class MsgType:
    HELLO = 0x01
    LOAD_COMPONENT = 0x02
    UPDATE_COMPONENT = 0x03
    REMOVE_COMPONENT = 0x04
    DATA_UPDATE = 0x05
    EXECUTE_SCRIPT = 0x06
    USER_ACTION = 0x07
    ERROR = 0x08
    LOAD_JS_MODULE = 0x09
    BINARY_MODE_READY = 0x10


class ValueType:
    NULL = 0x00
    STRING = 0x01
    INT32 = 0x02
    FLOAT64 = 0x03
    BOOL = 0x04
    ARRAY = 0x05
    MAP = 0x06
    UINT32 = 0x07


class ActionCode:
    """Kody akcji USER_ACTION (zgodnie z binary-protocol.md i app_api.h)."""
    CLICK = 0x01
    INPUT = 0x02
    CHANGE = 0x03
    FOCUS = 0x04
    BLUR = 0x05
    SUBMIT = 0x06
    KEYDOWN = 0x07
    KEYUP = 0x08


# =============================================================================
# BinaryWriter - Tworzenie komunikatów binarnych
# =============================================================================

class BinaryWriter:
    """Tworzy komunikaty binarne zgodnie z protokołem."""
    
    def __init__(self, initial_size: int = 1024):
        self.buffer = bytearray(initial_size)
        self.offset = 0
        self.header_offset = 0
        self.pending_msg_type = 0
        self.pending_flags = 0
    
    def _ensure_capacity(self, bytes_needed: int) -> None:
        if self.offset + bytes_needed > len(self.buffer):
            new_size = max(len(self.buffer) * 2, self.offset + bytes_needed)
            new_buffer = bytearray(new_size)
            new_buffer[:self.offset] = self.buffer[:self.offset]
            self.buffer = new_buffer
    
    def write_uint8(self, val: int) -> None:
        self._ensure_capacity(1)
        self.buffer[self.offset] = val & 0xFF
        self.offset += 1
    
    def write_uint16(self, val: int) -> None:
        self._ensure_capacity(2)
        struct.pack_into('>H', self.buffer, self.offset, val & 0xFFFF)
        self.offset += 2
    
    def write_uint32(self, val: int) -> None:
        self._ensure_capacity(4)
        struct.pack_into('>I', self.buffer, self.offset, val & 0xFFFFFFFF)
        self.offset += 4
    
    def write_int32(self, val: int) -> None:
        self._ensure_capacity(4)
        struct.pack_into('>i', self.buffer, self.offset, val)
        self.offset += 4
    
    def write_string(self, s: str) -> None:
        encoded = s.encode('utf-8')
        self.write_uint16(len(encoded))
        self._ensure_capacity(len(encoded))
        self.buffer[self.offset:self.offset + len(encoded)] = encoded
        self.offset += len(encoded)
    
    def write_value(self, val) -> None:
        if val is None:
            self.write_uint8(ValueType.NULL)
        elif isinstance(val, bool):
            self.write_uint8(ValueType.BOOL)
            self.write_uint8(1 if val else 0)
        elif isinstance(val, int):
            if val >= 0:
                self.write_uint8(ValueType.UINT32)
                self.write_uint32(val)
            else:
                self.write_uint8(ValueType.INT32)
                self.write_int32(val)
        elif isinstance(val, float):
            self.write_uint8(ValueType.FLOAT64)
            self._ensure_capacity(8)
            struct.pack_into('>d', self.buffer, self.offset, val)
            self.offset += 8
        elif isinstance(val, str):
            self.write_uint8(ValueType.STRING)
            self.write_string(val)
        elif isinstance(val, list):
            self.write_uint8(ValueType.ARRAY)
            self.write_uint16(len(val))
            for item in val:
                self.write_value(item)
        elif isinstance(val, dict):
            self.write_uint8(ValueType.MAP)
            self.write_map(val)
        else:
            raise ValueError(f"Unsupported value type: {type(val)}")
    
    def write_map(self, m: dict) -> None:
        self.write_uint16(len(m))
        for key, val in m.items():
            self.write_string(key)
            self.write_value(val)
    
    def start_message(self, msg_type: int, flags: int = 0) -> None:
        self.header_offset = self.offset
        self.offset += 8  # Rezerwuj miejsce na nagłówek
        self.pending_msg_type = msg_type
        self.pending_flags = flags
    
    def end_message(self) -> None:
        payload_len = self.offset - self.header_offset - 8
        self.buffer[self.header_offset] = 0x01  # version
        self.buffer[self.header_offset + 1] = self.pending_msg_type
        self.buffer[self.header_offset + 2] = self.pending_flags
        self.buffer[self.header_offset + 3] = 0x00  # reserved
        struct.pack_into('>I', self.buffer, self.header_offset + 4, payload_len)
    
    def get_bytes(self) -> bytes:
        return bytes(self.buffer[:self.offset])
    
    def reset(self) -> None:
        self.offset = 0


# =============================================================================
# BinaryReader - Parsowanie komunikatów binarnych
# =============================================================================

class BinaryReader:
    """Parsuje komunikaty binarne zgodnie z protokołem."""
    
    def __init__(self, data: bytes):
        self.data = data
        self.offset = 0
    
    def read_uint8(self) -> int:
        val = self.data[self.offset]
        self.offset += 1
        return val
    
    def read_uint16(self) -> int:
        val = struct.unpack_from('>H', self.data, self.offset)[0]
        self.offset += 2
        return val
    
    def read_uint32(self) -> int:
        val = struct.unpack_from('>I', self.data, self.offset)[0]
        self.offset += 4
        return val
    
    def read_int32(self) -> int:
        val = struct.unpack_from('>i', self.data, self.offset)[0]
        self.offset += 4
        return val
    
    def read_string(self) -> str:
        length = self.read_uint16()
        if length == 0:
            return ''
        val = self.data[self.offset:self.offset + length].decode('utf-8')
        self.offset += length
        return val
    
    def read_header(self) -> dict:
        return {
            'version': self.read_uint8(),
            'msg_type': self.read_uint8(),
            'flags': self.read_uint8(),
            'reserved': self.read_uint8(),
            'payload_len': self.read_uint32()
        }
    
    def read_value(self, value_type: int):
        if value_type == ValueType.NULL:
            return None
        elif value_type == ValueType.STRING:
            return self.read_string()
        elif value_type == ValueType.INT32:
            return self.read_int32()
        elif value_type == ValueType.UINT32:
            return self.read_uint32()
        elif value_type == ValueType.FLOAT64:
            val = struct.unpack_from('>d', self.data, self.offset)[0]
            self.offset += 8
            return val
        elif value_type == ValueType.BOOL:
            return self.read_uint8() != 0
        elif value_type == ValueType.ARRAY:
            return self.read_array()
        elif value_type == ValueType.MAP:
            return self.read_map()
        else:
            raise ValueError(f"Unknown value type: 0x{value_type:02x}")
    
    def read_array(self) -> list:
        count = self.read_uint16()
        arr = []
        for _ in range(count):
            value_type = self.read_uint8()
            arr.append(self.read_value(value_type))
        return arr
    
    def read_map(self) -> dict:
        count = self.read_uint16()
        m = {}
        for _ in range(count):
            key = self.read_string()
            value_type = self.read_uint8()
            m[key] = self.read_value(value_type)
        return m


# =============================================================================
# WebSocket Session
# =============================================================================

@dataclass
class SessionStats:
    """Statystyki pojedynczej sesji."""
    connect_time: float = 0.0
    handshake_time: float = 0.0
    requests_sent: int = 0
    responses_received: int = 0
    latencies: list = field(default_factory=list)
    errors: list = field(default_factory=list)


class WebSocketSession:
    """Pojedyncza sesja WebSocket z obsługą protokołu binarnego."""
    
    def __init__(self, host: str, port: int, session_id: int):
        self.host = host
        self.port = port
        self.session_id = session_id
        self.reader: Optional[asyncio.StreamReader] = None
        self.writer: Optional[asyncio.StreamWriter] = None
        self.stats = SessionStats()
        self.connected = False
        self.binary_mode = False
        self._receive_task: Optional[asyncio.Task] = None
        self._frame_buffer: bytearray = bytearray()  # Buffer for partial WebSocket frames
    
    async def connect(self) -> bool:
        """Nawiązuje połączenie WebSocket."""
        start_time = time.time()
        
        try:
            # Połącz TCP
            self.reader, self.writer = await asyncio.open_connection(
                self.host, self.port
            )
            
            # Wykonaj handshake WebSocket
            await self._ws_handshake()
            
            self.stats.connect_time = time.time() - start_time
            self.connected = True
            
            return True
            
        except Exception as e:
            self.stats.errors.append(f"Connect error: {e}")
            return False
    
    async def _ws_handshake(self) -> None:
        """Wykonuje handshake WebSocket."""
        import secrets
        import hashlib
        import base64
        
        try:
            # Generuj klucz handshake
            key = base64.b64encode(secrets.token_bytes(16)).decode()
            
            # Wyślij handshake HTTP
            handshake = (
                f"GET / HTTP/1.1\r\n"
                f"Host: {self.host}:{self.port}\r\n"
                f"Upgrade: websocket\r\n"
                f"Connection: Upgrade\r\n"
                f"Sec-WebSocket-Key: {key}\r\n"
                f"Sec-WebSocket-Version: 13\r\n"
                f"\r\n"
            )
            
            self.writer.write(handshake.encode())
            await self.writer.drain()
            print(f"[DEBUG] Handshake sent")
            
            # Czytaj odpowiedź handshake
            response = b""
            while b"\r\n\r\n" not in response:
                chunk = await self.reader.read(1024)
                if not chunk:
                    raise Exception("Handshake failed - no response")
                response += chunk
            
            # Sprawdź czy handshake się powiódł
            if b"101" not in response.split(b"\r\n")[0]:
                raise Exception(f"Handshake failed: {response.decode()}")
            
            # Zachowaj dane po \r\n\r\n (mogą zawierać ramki WS)
            header_end = response.find(b"\r\n\r\n")
            extra_data = response[header_end + 4:]
            if extra_data:
                self._frame_buffer.extend(extra_data)
                print(f"[DEBUG] Buffered {len(extra_data)} bytes after handshake")
            
            print(f"[DEBUG] Handshake OK, waiting for HELLO")
            
            # Czekaj na HELLO (JSON)
            hello_msg = await self._receive_ws_frame()
            hello_data = json.loads(hello_msg)
            
            if hello_data.get("type") != "HELLO":
                raise Exception(f"Expected HELLO, got: {hello_data}")
            
            print(f"[DEBUG] HELLO received, waiting for LOAD_JS_MODULE")
            
            # Czekaj na LOAD_JS_MODULE (JSON)
            js_module_msg = await self._receive_ws_frame()
            js_module_data = json.loads(js_module_msg)
            
            if js_module_data.get("type") != "LOAD_JS_MODULE":
                raise Exception(f"Expected LOAD_JS_MODULE, got: {js_module_data}")
            
            print(f"[DEBUG] LOAD_JS_MODULE received, starting receive loop")
            
            # Uruchom pętlę odbierania w tle PRZED wysłaniem BINARY_MODE_READY
            # Dzięki temu będziemy gotowi odebrać LOAD_COMPONENT
            self._receive_task = asyncio.create_task(self._receive_loop())
            
            print(f"[DEBUG] Receive loop started, sending BINARY_MODE_READY")
            
            # Wyślij BINARY_MODE_READY
            await self._send_binary_ready()
            
            print(f"[DEBUG] BINARY_MODE_READY sent, handshake complete")
            
            self.stats.handshake_time = time.time() - self.stats.connect_time
            self.binary_mode = True
            
        except Exception as e:
            print(f"[DEBUG] Exception in _ws_handshake: {e}")
            raise
    
    async def _send_binary_ready(self) -> None:
        """Wysyła komunikat BINARY_MODE_READY."""
        writer = BinaryWriter(8)
        writer.start_message(MsgType.BINARY_MODE_READY)
        writer.end_message()
        data = writer.get_bytes()
        print(f"[DEBUG] Sending BINARY_MODE_READY: {data.hex()} (len={len(data)})")
        await self._send_ws_frame(data)
        print(f"[DEBUG] BINARY_MODE_READY sent successfully")
    
    async def _send_ws_frame(self, data: bytes) -> None:
        """Wysyła ramkę WebSocket."""
        import os
        frame = bytearray()
        
        # FIN + opcode (binary = 0x02)
        frame.append(0x82)
        
        # Length (with mask bit set)
        length = len(data)
        if length <= 125:
            frame.append(0x80 | length)  # 0x80 = mask bit
        elif length <= 65535:
            frame.append(0x80 | 126)
            frame.extend(struct.pack('>H', length))
        else:
            frame.append(0x80 | 127)
            frame.extend(struct.pack('>Q', length))
        
        # Masking key (4 random bytes) - REQUIRED for client-to-server frames
        mask = os.urandom(4)
        frame.extend(mask)
        
        # Masked payload (XOR each byte with mask key)
        masked_data = bytes(b ^ mask[i % 4] for i, b in enumerate(data))
        frame.extend(masked_data)
        
        self.writer.write(frame)
        await self.writer.drain()
    
    async def _receive_ws_frame(self) -> bytes:
        """Odbiera ramkę WebSocket."""
        # Upewnij się, że mamy przynajmniej 2 bajty nagłówka
        while len(self._frame_buffer) < 2:
            chunk = await self.reader.read(4096)
            if not chunk:
                raise Exception("Connection closed")
            self._frame_buffer.extend(chunk)
        
        # Parsuj nagłówek
        fin = (self._frame_buffer[0] & 0x80) != 0
        opcode = self._frame_buffer[0] & 0x0F
        masked = (self._frame_buffer[1] & 0x80) != 0
        length = self._frame_buffer[1] & 0x7F
        
        # Oblicz ile bajtów potrzebujemy na długość
        header_size = 2
        if length == 126:
            header_size = 4
        elif length == 127:
            header_size = 10
        
        # Upewnij się, że mamy pełny nagłówek
        while len(self._frame_buffer) < header_size:
            chunk = await self.reader.read(4096)
            if not chunk:
                raise Exception("Connection closed")
            self._frame_buffer.extend(chunk)
        
        # Parsuj długość
        if length == 126:
            length = struct.unpack('>H', self._frame_buffer[2:4])[0]
        elif length == 127:
            length = struct.unpack('>Q', self._frame_buffer[2:10])[0]
        
        # Oblicz całkowity rozmiar ramki
        mask_size = 4 if masked else 0
        total_size = header_size + mask_size + length
        
        # print(f"[DEBUG] WS frame: opcode=0x{opcode:02x}, fin={fin}, masked={masked}, len={length}")
        
        # Upewnij się, że mamy całą ramkę
        while len(self._frame_buffer) < total_size:
            chunk = await self.reader.read(4096)
            if not chunk:
                raise Exception("Connection closed")
            self._frame_buffer.extend(chunk)
        
        # Wyciągnij mask i payload
        mask = None
        if masked:
            mask = bytes(self._frame_buffer[header_size:header_size + mask_size])
        
        payload_start = header_size + mask_size
        payload = bytes(self._frame_buffer[payload_start:payload_start + length])
        
        # Usuń przetworzoną ramkę z bufora
        del self._frame_buffer[:total_size]
        
        if masked and mask:
            payload = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))
        
        # Debug: pokaż pierwsze 100 znaków payload
        # if opcode == 0x01:  # Text frame
        #     # print(f"[DEBUG] Text payload: {payload[:100].decode('utf-8', errors='replace')}...")
        # elif opcode == 0x02:  # Binary frame
        #     # print(f"[DEBUG] Binary payload: {payload[:20].hex()}...")
        
        return payload
    
    async def _receive_loop(self) -> None:
        """Pętla odbierania wiadomości w tle."""
        try:
            while self.connected:
                data = await self._receive_ws_frame()
                if not data:
                    break
                
                # Parsuj nagłówek
                if data[0] == 0x01:  # Binary protocol version
                    msg_type = data[1]
                    
                    if msg_type == MsgType.UPDATE_COMPONENT:
                        self.stats.responses_received += 1
                    elif msg_type == MsgType.DATA_UPDATE:
                        # Counter button wysyła DATA_UPDATE (0x05)
                        self.stats.responses_received += 1
                    elif msg_type == MsgType.ERROR:
                        reader = BinaryReader(data)
                        reader.read_header()
                        code = reader.read_uint16()
                        msg = reader.read_string()
                        self.stats.errors.append(f"Server error {code}: {msg}")
                        
        except asyncio.CancelledError:
            pass
        except Exception as e:
            if self.connected:
                self.stats.errors.append(f"Receive error: {e}")
    
    async def send_counter_click(self) -> float:
        """
        Wysyła USER_ACTION click na counter button i czeka na odpowiedź.
        
        Counter button jest dostępny od razu po połączeniu (domyślny widok).
        Serwer odpowiada DATA_UPDATE z nową wartością licznika.
        
        Returns: RTT (Round-Trip Time) w sekundach
        """
        if not self.binary_mode:
            return 0.0
        
        # Zapisz stan przed wysłaniem
        responses_before = self.stats.responses_received
        start_time = time.time()
        
        # Zbuduj USER_ACTION dla counter-btn
        writer = BinaryWriter(256)
        writer.start_message(MsgType.USER_ACTION)
        writer.write_string("counter-btn")  # component_id
        writer.write_uint8(ActionCode.CLICK)  # action (uint8)
        writer.write_map({"shiftKey": False, "ctrlKey": False, "altKey": False})
        writer.end_message()
        
        await self._send_ws_frame(writer.get_bytes())
        self.stats.requests_sent += 1
        
        # Czekaj na odpowiedź (z timeout)
        timeout = 5.0  # 5 sekund timeout
        wait_start = time.time()
        while self.stats.responses_received <= responses_before:
            if time.time() - wait_start > timeout:
                self.stats.errors.append("Timeout waiting for response")
                return time.time() - start_time
            await asyncio.sleep(0.001)  # 1ms poll interval
        
        rtt = time.time() - start_time
        self.stats.latencies.append(rtt)
        
        return rtt
    
    async def send_echo(self, text: str) -> float:
        """
        Wysyła USER_ACTION input na echo-input.
        
        UWAGA: Wymaga przełączenia na widok echo (kliknięcie nav-echo-btn).
        Domyślnie aplikacja startuje z widokiem counter.
        """
        if not self.binary_mode:
            return 0.0
        
        start_time = time.time()
        
        # Zbuduj USER_ACTION
        writer = BinaryWriter(256)
        writer.start_message(MsgType.USER_ACTION)
        writer.write_string("echo-input")  # component_id
        writer.write_uint8(ActionCode.INPUT)  # action (uint8)
        writer.write_map({"value": text})  # data
        writer.end_message()
        
        await self._send_ws_frame(writer.get_bytes())
        self.stats.requests_sent += 1
        self.stats.latencies.append(time.time() - start_time)
        
        return time.time() - start_time
    
    async def switch_to_echo_view(self) -> float:
        """Przełącza na widok echo (kliknięcie nav-echo-btn)."""
        if not self.binary_mode:
            return 0.0
        
        start_time = time.time()
        
        writer = BinaryWriter(256)
        writer.start_message(MsgType.USER_ACTION)
        writer.write_string("nav-echo-btn")  # component_id
        writer.write_uint8(ActionCode.CLICK)  # action (uint8)
        writer.write_map({"shiftKey": False, "ctrlKey": False, "altKey": False})
        writer.end_message()
        
        await self._send_ws_frame(writer.get_bytes())
        
        # Czekaj na załadowanie widoku echo
        await asyncio.sleep(0.1)
        
        return time.time() - start_time
    
    async def close(self) -> None:
        """Zamyka połączenie."""
        self.connected = False
        
        if self._receive_task:
            self._receive_task.cancel()
            try:
                await self._receive_task
            except asyncio.CancelledError:
                pass
        
        if self.writer:
            # Wyślij close frame
            try:
                close_frame = bytes([0x88, 0x00])  # Close frame
                self.writer.write(close_frame)
                await self.writer.drain()
            except:
                pass
            finally:
                self.writer.close()
                try:
                    await self.writer.wait_closed()
                except:
                    pass


# =============================================================================
# Benchmark Runner
# =============================================================================

@dataclass
class BenchmarkResult:
    """Wyniki benchmarku."""
    total_sessions: int = 0
    successful_sessions: int = 0
    failed_sessions: int = 0
    total_requests: int = 0
    total_responses: int = 0
    requests_per_second: float = 0.0
    avg_connect_time: float = 0.0
    avg_handshake_time: float = 0.0
    avg_latency: float = 0.0
    median_latency: float = 0.0
    p99_latency: float = 0.0
    errors: list = field(default_factory=list)
    
    def __str__(self) -> str:
        return (
            f"\n{'='*60}\n"
            f"WYNIKI BENCHMARKU\n"
            f"{'='*60}\n"
            f"Sesje:\n"
            f"  - Próby: {self.total_sessions}\n"
            f"  - Sukces: {self.successful_sessions}\n"
            f"  - Porażki: {self.failed_sessions}\n"
            f"\n"
            f"Wydajność:\n"
            f"  - Wysłane requesty: {self.total_requests}\n"
            f"  - Otrzymane odpowiedzi: {self.total_responses}\n"
            f"  - Requesty/s: {self.requests_per_second:.2f}\n"
            f"\n"
            f"Czasy:\n"
            f"  - Średni czas połączenia: {self.avg_connect_time*1000:.2f}ms\n"
            f"  - Średni czas handshake: {self.avg_handshake_time*1000:.2f}ms\n"
            f"  - Średnia latencja: {self.avg_latency*1000:.2f}ms\n"
            f"  - Mediana latencji: {self.median_latency*1000:.2f}ms\n"
            f"  - P99 latencja: {self.p99_latency*1000:.2f}ms\n"
            f"\n"
            f"Błędy: {len(self.errors)}\n"
            f"{'='*60}\n"
        )


class Benchmark:
    """Główna klasa benchmarku."""
    
    def __init__(self, host: str, port: int):
        self.host = host
        self.port = port
        self.sessions: list[WebSocketSession] = []
    
    async def run(
        self,
        num_clients: int,
        requests_per_client: int,
        ramp_up: bool = False
    ) -> BenchmarkResult:
        """
        Uruchamia benchmark.
        
        Args:
            num_clients: Liczba równoległych klientów
            requests_per_client: Liczba requestów na klienta
            ramp_up: Czy stopniowo zwiększać obciążenie
        """
        result = BenchmarkResult()
        result.total_sessions = num_clients
        
        print(f"\n🚀 Start benchmarku:")
        print(f"   - Host: {self.host}:{self.port}")
        print(f"   - Klienci: {num_clients}")
        print(f"   - Requesty/klient: {requests_per_client}")
        print(f"   - Ramp-up: {'tak' if ramp_up else 'nie'}")
        print()
        
        # Faza 1: Nawiązywanie połączeń
        print("📡 Faza 1: Nawiązywanie połączeń...")
        
        if ramp_up:
            # Stopniowe dodawanie klientów
            batch_size = max(1, num_clients // 10)
            for i in range(0, num_clients, batch_size):
                batch_end = min(i + batch_size, num_clients)
                tasks = [
                    self._create_session(j)
                    for j in range(i, batch_end)
                ]
                await asyncio.gather(*tasks)
                print(f"   Połączono: {batch_end}/{num_clients}")
                await asyncio.sleep(0.1)  # Krótka przerwa między batchami
        else:
            # Wszystkie naraz
            tasks = [
                self._create_session(i)
                for i in range(num_clients)
            ]
            await asyncio.gather(*tasks)
        
        # Policz sukcesy/porażki
        for session in self.sessions:
            if session.connected and session.binary_mode:
                result.successful_sessions += 1
            else:
                result.failed_sessions += 1
        
        print(f"   ✅ Połączono: {result.successful_sessions}")
        print(f"   ❌ Porażki: {result.failed_sessions}")
        
        if result.successful_sessions == 0:
            result.errors = ["Brak udanych połączeń"]
            return result
        
        # Faza 2: Wysyłanie requestów
        print(f"\n📨 Faza 2: Wysyłanie requestów...")
        
        start_time = time.time()
        
        # Uruchom wysyłanie równoległe
        tasks = [
            self._send_requests(session, requests_per_client)
            for session in self.sessions
            if session.connected
        ]
        await asyncio.gather(*tasks)
        
        elapsed = time.time() - start_time
        
        # Faza 3: Czekaj na odpowiedzi (z timeout)
        print(f"\n⏳ Faza 3: Oczekiwanie na odpowiedzi...")
        await asyncio.sleep(1.0)  # Daj czas na przetworzenie
        
        # Zbierz statystyki
        all_latencies = []
        all_connect_times = []
        all_handshake_times = []
        
        for session in self.sessions:
            result.total_requests += session.stats.requests_sent
            result.total_responses += session.stats.responses_received
            all_latencies.extend(session.stats.latencies)
            all_connect_times.append(session.stats.connect_time)
            all_handshake_times.append(session.stats.handshake_time)
            result.errors.extend(session.stats.errors)
        
        # Oblicz metryki
        result.requests_per_second = result.total_requests / elapsed if elapsed > 0 else 0
        
        if all_connect_times:
            result.avg_connect_time = mean(all_connect_times)
        if all_handshake_times:
            result.avg_handshake_time = mean(all_handshake_times)
        if all_latencies:
            result.avg_latency = mean(all_latencies)
            result.median_latency = median(all_latencies)
            sorted_latencies = sorted(all_latencies)
            p99_idx = int(len(sorted_latencies) * 0.99)
            result.p99_latency = sorted_latencies[min(p99_idx, len(sorted_latencies) - 1)]
        
        # Faza 4: Zamknięcie połączeń
        print(f"\n🔌 Faza 4: Zamykanie połączeń...")
        tasks = [session.close() for session in self.sessions]
        await asyncio.gather(*tasks, return_exceptions=True)
        
        return result
    
    async def _create_session(self, session_id: int) -> WebSocketSession:
        """Tworzy nową sesję."""
        session = WebSocketSession(self.host, self.port, session_id)
        await session.connect()
        self.sessions.append(session)
    
    async def _send_requests(
        self,
        session: WebSocketSession,
        num_requests: int
    ) -> None:
        """Wysyła requesty w sesji (counter click) - RÓWNOLEGLE.
        
        Wysyła wszystkie requesty naraz, a następnie czeka na wszystkie odpowiedzi.
        To pozwala na prawdziwe testowanie równoległych requestów.
        """
        # Zapisz stan przed wysłaniem
        responses_before = session.stats.responses_received
        
        # Wyślij wszystkie requesty naraz (bez czekania na odpowiedź)
        send_tasks = []
        for i in range(num_requests):
            try:
                # Używamy _send_counter_click_async który nie czeka na odpowiedź
                send_tasks.append(self._send_single_request(session))
            except Exception as e:
                session.stats.errors.append(f"Send error: {e}")
        
        # Wyślij wszystkie requesty równolegle
        if send_tasks:
            await asyncio.gather(*send_tasks, return_exceptions=True)
        
        # Czekaj na wszystkie odpowiedzi (z timeout)
        timeout = 10.0  # 10 sekund timeout na wszystkie odpowiedzi
        wait_start = time.time()
        expected_responses = responses_before + num_requests
        while session.stats.responses_received < expected_responses:
            if time.time() - wait_start > timeout:
                session.stats.errors.append(
                    f"Timeout: got {session.stats.responses_received - responses_before}/{num_requests} responses"
                )
                break
            await asyncio.sleep(0.001)  # 1ms poll interval
    
    async def _send_single_request(self, session: WebSocketSession) -> float:
        """Wysyła pojedynczy request bez czekania na odpowiedź.
        
        Zwraca czas wysłania (nie RTT).
        """
        if not session.binary_mode:
            return 0.0
        
        start_time = time.time()
        
        # Zbuduj USER_ACTION dla counter-btn
        writer = BinaryWriter(256)
        writer.start_message(MsgType.USER_ACTION)
        writer.write_string("counter-btn")  # component_id
        writer.write_uint8(ActionCode.CLICK)  # action (uint8)
        writer.write_map({"shiftKey": False, "ctrlKey": False, "altKey": False})
        writer.end_message()
        
        await session._send_ws_frame(writer.get_bytes())
        session.stats.requests_sent += 1
        
        return time.time() - start_time


# =============================================================================
# Stress Test - Zwiększanie obciążenia aż do upadku
# =============================================================================

async def stress_test(host: str, port: int, start_clients: int = 100, max_clients: int = 1000):
    """
    Stopniowo zwiększa obciążenie aż serwer przestanie odpowiadać.
    """
    print("\n" + "="*60)
    print("STRESS TEST - Zwiększanie obciążenia")
    print("="*60)
    
    current_clients = start_clients
    results = []
    
    while current_clients <= max_clients:
        print(f"\n--- Test z {current_clients} klientami ---")
        
        benchmark = Benchmark(host, port)
        result = await benchmark.run(
            num_clients=current_clients,
            requests_per_client=30,
            ramp_up=True
        )
        
        results.append((current_clients, result))
        print(result)
        
        # Sprawdź czy serwer nadal działa
        if result.successful_sessions == 0:
            print("\n🔴 SERWER UPADŁ - brak udanych połączeń!")
            break
        
        if result.failed_sessions > current_clients * 0.5:
            print(f"\n🟡 SERWER NIE STABILNY - {result.failed_sessions} porażek!")
            break
        
        # Zwiększ liczbę klientów
        current_clients = int(current_clients * 1.5)
    
    # Podsumowanie
    print("\n" + "="*60)
    print("PODSUMOWANIE STRESS TESTU")
    print("="*60)
    
    for clients, result in results:
        status = "✅" if result.failed_sessions == 0 else "⚠️"
        print(f"{status} {clients:4d} klientów: "
              f"{result.successful_sessions:4d} sesji, "
              f"{result.requests_per_second:8.1f} req/s, "
              f"{result.avg_latency*1000:6.1f}ms latency")
    
    return results


# =============================================================================
# Main
# =============================================================================

async def main():
    parser = argparse.ArgumentParser(
        description="Benchmark dla Streaming Frontend Framework"
    )
    parser.add_argument(
        "--host",
        default="127.0.0.1",
        help="Host serwera (domyślnie: 127.0.0.1)"
    )
    parser.add_argument(
        "--port",
        type=int,
        default=8089,
        help="Port serwera (domyślnie: 8089)"
    )
    parser.add_argument(
        "--clients",
        type=int,
        default=10,
        help="Liczba równoległych klientów (domyślnie: 10)"
    )
    parser.add_argument(
        "--requests",
        type=int,
        default=100,
        help="Liczba requestów na klienta (domyślnie: 100)"
    )
    parser.add_argument(
        "--ramp-up",
        action="store_true",
        help="Stopniowo zwiększaj liczbę klientów"
    )
    parser.add_argument(
        "--stress",
        action="store_true",
        help="Uruchom stress test (zwiększaj obciążenie aż do upadku)"
    )
    
    args = parser.parse_args()
    
    if args.stress:
        await stress_test(args.host, args.port)
    else:
        benchmark = Benchmark(args.host, args.port)
        result = await benchmark.run(
            num_clients=args.clients,
            requests_per_client=args.requests,
            ramp_up=args.ramp_up
        )
        print(result)


if __name__ == "__main__":
    asyncio.run(main())