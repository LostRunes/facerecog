import cv2
import numpy as np
import socket
import struct
import pickle
import threading

# ====================== CONFIG ======================
ESP_IP = '10.77.166.120'  # ESP32 IP
PORT = 8000

# Load LBPH model
recognizer = cv2.face.LBPHFaceRecognizer_create()
recognizer.read('lbph_model.yml')

# Load label map
with open('labels.pkl', 'rb') as f:
    label_map = pickle.load(f)

# Haar cascade
face_cascade = cv2.CascadeClassifier(cv2.data.haarcascades + 'haarcascade_frontalface_default.xml')

# Shared variable for the latest frame
latest_frame = None
lock = threading.Lock()

# ==================== HELPER FUNCTIONS ====================
def recv_all(sock, length):
    """Receive exact number of bytes from the socket."""
    data = b''
    while len(data) < length:
        packet = sock.recv(length - len(data))
        if not packet:
            return None
        data += packet
    return data

# ==================== STREAM THREAD ====================
def stream_thread():
    """Continuously receive frames from ESP32 and update latest_frame."""
    global latest_frame
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    print(f"Connecting to ESP32 at {ESP_IP}:{PORT}...")
    s.connect((ESP_IP, PORT))
    print("Connected to ESP32")

    while True:
        header = recv_all(s, 4)
        if not header:
            break
        frame_len = struct.unpack('>I', header)[0]
        jpg = recv_all(s, frame_len)
        if jpg is None:
            break

        img = cv2.imdecode(np.frombuffer(jpg, np.uint8), cv2.IMREAD_COLOR)
        with lock:
            latest_frame = img  # update shared frame

    s.close()

# ==================== MAIN PROCESSING LOOP ====================
def main_loop():
    global latest_frame
    while True:
        frame = None
        with lock:
            if latest_frame is not None:
                frame = latest_frame.copy()
                latest_frame = None  # drop old frame to avoid backlog

        if frame is not None:
            # Resize frame for faster face detection
            small_frame = cv2.resize(frame, (320, 240))
            gray = cv2.cvtColor(small_frame, cv2.COLOR_BGR2GRAY)
            faces = face_cascade.detectMultiScale(gray, 1.1, 5, minSize=(40,40))

            for (x, y, w, h) in faces:
                face_roi = gray[y:y+h, x:x+w]
                face_resized = cv2.resize(face_roi, (200, 200))
                label, conf = recognizer.predict(face_resized)
                name = label_map.get(label, "Unknown")

                # Scale coordinates back to full-size frame
                scale_x = frame.shape[1] / small_frame.shape[1]
                scale_y = frame.shape[0] / small_frame.shape[0]
                cv2.rectangle(frame,
                              (int(x*scale_x), int(y*scale_y)),
                              (int((x+w)*scale_x), int((y+h)*scale_y)),
                              (0, 255, 0), 2)
                cv2.putText(frame, f"{name} {conf:.0f}",
                            (int(x*scale_x), int(y*scale_y)-10),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)

            cv2.imshow("ESP32 LBPH Recognition", frame)

        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

    cv2.destroyAllWindows()

# ==================== MAIN ====================
if __name__ == "__main__":
    t = threading.Thread(target=stream_thread, daemon=True)
    t.start()
    main_loop()
