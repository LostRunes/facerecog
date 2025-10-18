import cv2
import os
import numpy as np

SAVE_DIR = 'faces'

# Initialize recognizer
recognizer = cv2.face.LBPHFaceRecognizer_create()

faces = []
labels = []
label_map = {}
current_label = 0

for person_name in os.listdir(SAVE_DIR):
    person_folder = os.path.join(SAVE_DIR, person_name)
    if not os.path.isdir(person_folder):
        continue
    label_map[current_label] = person_name
    for img_name in os.listdir(person_folder):
        img_path = os.path.join(person_folder, img_name)
        img = cv2.imread(img_path, cv2.IMREAD_GRAYSCALE)
        img_resized = cv2.resize(img, (200,200))
        faces.append(img_resized)
        labels.append(current_label)
    current_label += 1

faces = np.array(faces)
labels = np.array(labels)

# Train recognizer
recognizer.train(faces, labels)
recognizer.save('lbph_model.yml')

# Save label map
import pickle
with open('labels.pkl', 'wb') as f:
    pickle.dump(label_map, f)

print("Training complete. Model and labels saved.")
