const express = require("express");
const admin = require("firebase-admin");
const path = require("path");

// Khởi tạo Firebase Admin với service account key
const serviceAccount = require("./serviceAccountKey.json");
admin.initializeApp({
  credential: admin.credential.cert(serviceAccount),
  databaseURL:
    "https://btnhom-644a9-default-rtdb.asia-southeast1.firebasedatabase.app",
});

const db = admin.database();
const app = express();
const PORT = process.env.PORT || 3000;

app.use(express.json());
app.use(express.static(path.join(__dirname, "public")));

// API nhận lệnh điều khiển từ giao diện
app.post("/api/control", async (req, res) => {
  try {
    const { device, manual, state } = req.body;
    // Ghi vào Firebase Realtime Database
    await db.ref(`controls/${device}`).update({ manual, state });
    res.json({ success: true });
  } catch (err) {
    res.status(500).json({ error: err.message });
  }
});

// Route chính trả về giao diện
app.get("/", (req, res) => {
  res.sendFile(path.join(__dirname, "public", "index.html"));
});

app.listen(PORT, () => {
  console.log(`Server running on http://localhost:${PORT}`);
});
