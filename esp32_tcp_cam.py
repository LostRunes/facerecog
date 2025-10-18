import cv2
import numpy as np
import socket
import struct
import pickle

ESP_IP = 'ESP32_IP_HERE'
PORT = 8000

# Load LBPH model
recognizer = cv2.face.LBPHFaceRecognizer_create()
recognizer.read('lbph_model.yml')

# Load label map
with open('labels.pkl', 'rb') as f:
    label_map = pickle.load(f)

# Haar cascade
face_cascade = cv2.CascadeClassifier(cv2.data.haarcascades + 'haarcascade_frontalface_default.xml')

def recv_all(sock, length):
    data = b''
    while len(data) < length:
        packet = sock.recv(length - len(data))
        if not packet:
            return None
        data += packet
    return data

def handle_stream():
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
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
        gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
        faces = face_cascade.detectMultiScale(gray, 1.1, 5, minSize=(40,40))

        for (x,y,w,h) in faces:
            face_roi = gray[y:y+h, x:x+w]
            face_resized = cv2.resize(face_roi, (200,200))
            label, conf = recognizer.predict(face_resized)
            name = label_map.get(label, "Unknown")
            cv2.rectangle(img, (x,y), (x+w,y+h), (0,255,0),2)
            cv2.putText(img, f"{name} {conf:.0f}", (x, y-10), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0,255,0),2)

        cv2.imshow("ESP32 LBPH Recognition", img)
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

    s.close()
    cv2.destroyAllWindows()

if __name__ == '__main__':
    handle_stream()
