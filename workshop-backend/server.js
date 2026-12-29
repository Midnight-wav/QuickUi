'use strict';

const crypto = require('crypto');
const express = require('express');
const cors = require('cors');
const { Firestore } = require('@google-cloud/firestore');
const { moderateQuiPack } = require('./moderation');

const app = express();
app.use(cors());
app.use(express.json({ limit: '16mb' }));

const DATABASE_ID = process.env.FIRESTORE_DATABASE_ID || 'quickui-workshop-db';
const PROJECT_ID = process.env.GOOGLE_CLOUD_PROJECT || process.env.GCP_PROJECT || 'inspiring-gauge-ttpdm';

const db = new Firestore({
  projectId: PROJECT_ID,
  databaseId: DATABASE_ID
});

const PACKS_COL = 'workshop_packs';
const USERS_COL = 'workshop_users';
const TOKENS_COL = 'moderation_tokens';
const MAX_PACK_BYTES = 10 * 1024 * 1024; // 10 MiB max .qui pack
const CHUNK_CHAR_SIZE = 480000;          // ~480 KB per Firestore chunk doc (safely < 1 MiB limit)

function makeUserKey(accountId, username) {
  const acc = Number(accountId) || 0;
  if (acc > 0) return `acc_${acc}`;
  const clean = String(username || 'player').toLowerCase().replace(/[^a-z0-9_-]/g, '').slice(0, 40) || 'player';
  return `name_${clean}`;
}

function sha256Hex(buf) {
  return crypto.createHash('sha256').update(buf).digest('hex');
}

// ============================================================================
// Health Check
// ============================================================================

app.get('/', (_req, res) => {
  res.json({
    ok: true,
    service: 'QuickUi Texture Pack Workshop API',
    version: '1.0.0',
    database: DATABASE_ID
  });
});

app.get('/health', (_req, res) => {
  res.json({ ok: true });
});

// ============================================================================
// 1. Check for NSFW & Slurs ("Checking for nsfw....") -> Issues approval token!
// ============================================================================

app.post('/api/workshop/check-nsfw', async (req, res) => {
  try {
    const {
      name = 'My Texture Pack',
      description = '',
      authorName = 'Player',
      packBase64 = ''
    } = req.body || {};

    if (!packBase64 || typeof packBase64 !== 'string') {
      return res.status(400).json({ approved: false, reason: 'Missing .qui pack data.' });
    }

    const packBuffer = Buffer.from(packBase64, 'base64');
    if (!packBuffer.length) {
      return res.status(400).json({ approved: false, reason: 'Empty .qui pack file.' });
    }
    if (packBuffer.length > MAX_PACK_BYTES) {
      return res.status(413).json({
        approved: false,
        reason: `Pack too large (${(packBuffer.length / (1024 * 1024)).toFixed(1)} MB). Max size is 10 MB.`
      });
    }

    const result = await moderateQuiPack({
      name: String(name).slice(0, 80),
      description: String(description).slice(0, 260),
      authorName: String(authorName).slice(0, 48),
      packBuffer
    });

    if (!result.approved) {
      return res.json({
        approved: false,
        reason: result.reason || 'Pack failed NSFW / slur moderation check.',
        flags: result.flags || []
      });
    }

    const packHash = sha256Hex(packBuffer);
    const tokenId = `mod_${crypto.randomBytes(16).toString('hex')}`;
    const now = Date.now();

    await db.collection(TOKENS_COL).doc(tokenId).set({
      tokenId,
      sha256: packHash,
      itemSummary: result.itemSummary || '',
      createdAt: now,
      expiresAt: now + 15 * 60 * 1000,
      used: false
    });

    return res.json({
      approved: true,
      approvalToken: tokenId,
      sha256: packHash,
      itemSummary: result.itemSummary || '',
      summary: result.summary || 'Approved! Ready to publish to Workshop.'
    });
  } catch (err) {
    console.error('[check-nsfw] error:', err);
    return res.status(500).json({ approved: false, reason: 'Moderation check error. Please try again.' });
  }
});

// ============================================================================
// 2. Publish Approved .qui Pack to Multiplayer Workshop + Award Workshop Point!
// ============================================================================

app.post('/api/workshop/publish', async (req, res) => {
  try {
    const {
      approvalToken = '',
      name = 'My Texture Pack',
      description = '',
      authorName = 'Player',
      authorAccountId = 0,
      packBase64 = ''
    } = req.body || {};

    if (!approvalToken || !packBase64) {
      return res.status(400).json({ ok: false, error: 'Approval token and .qui pack data are required.' });
    }

    const packBuffer = Buffer.from(packBase64, 'base64');
    if (!packBuffer.length || packBuffer.length > MAX_PACK_BYTES) {
      return res.status(400).json({ ok: false, error: 'Invalid .qui pack size.' });
    }

    // Verify moderation approval token matches exact pack hash
    const tokenRef = db.collection(TOKENS_COL).doc(String(approvalToken));
    const tokenSnap = await tokenRef.get();
    if (!tokenSnap.exists) {
      return res.status(403).json({ ok: false, error: 'Moderation approval token not found or expired.' });
    }
    const tokenData = tokenSnap.data();
    const actualHash = sha256Hex(packBuffer);
    if (tokenData.used || Date.now() > tokenData.expiresAt || tokenData.sha256 !== actualHash) {
      return res.status(403).json({ ok: false, error: 'Approval token invalid or pack modified after NSFW check.' });
    }

    // Mark token used
    await tokenRef.update({ used: true });

    const cleanName = String(name).trim().slice(0, 64) || 'Untitled Pack';
    const cleanDesc = String(description).trim().slice(0, 220);
    const cleanAuthor = String(authorName).trim().slice(0, 40) || 'Player';
    const accId = Number(authorAccountId) || 0;
    const userKey = makeUserKey(accId, cleanAuthor);

    const packId = `qui_${Date.now().toString(36)}_${crypto.randomBytes(4).toString('hex')}`;
    const chunks = [];
    for (let offset = 0; offset < packBase64.length; offset += CHUNK_CHAR_SIZE) {
      chunks.push(packBase64.slice(offset, offset + CHUNK_CHAR_SIZE));
    }

    const packDoc = {
      id: packId,
      name: cleanName,
      description: cleanDesc,
      authorName: cleanAuthor,
      authorAccountId: accId,
      authorUserKey: userKey,
      itemSummary: tokenData.itemSummary || 'QuickUi Pack',
      fileSizeBytes: packBuffer.length,
      chunkCount: chunks.length,
      downloads: 0,
      createdAt: Date.now(),
      approved: true
    };

    const packRef = db.collection(PACKS_COL).doc(packId);
    await packRef.set(packDoc);

    // Write .qui chunks in parallel batches
    const batchSize = 10;
    for (let i = 0; i < chunks.length; i += batchSize) {
      const batch = db.batch();
      for (let j = i; j < Math.min(i + batchSize, chunks.length); j++) {
        const chunkRef = packRef.collection('chunks').doc(String(j).padStart(4, '0'));
        batch.set(chunkRef, { index: j, data: chunks[j] });
      }
      await batch.commit();
    }

    // Increment author's Workshop Points atomically!
    const userRef = db.collection(USERS_COL).doc(userKey);
    const workshopPoints = await db.runTransaction(async (tx) => {
      const snap = await tx.get(userRef);
      const prevPoints = snap.exists ? (Number(snap.data().workshopPoints) || 0) : 0;
      const prevDownloads = snap.exists ? (Number(snap.data().totalDownloads) || 0) : 0;
      const nextPoints = prevPoints + 1;
      tx.set(userRef, {
        accountId: accId,
        username: cleanAuthor,
        workshopPoints: nextPoints,
        totalDownloads: prevDownloads,
        updatedAt: Date.now()
      }, { merge: true });
      return nextPoints;
    });

    return res.json({
      ok: true,
      pack: packDoc,
      workshopPoints
    });
  } catch (err) {
    console.error('[publish] error:', err);
    return res.status(500).json({ ok: false, error: 'Failed to publish pack to Workshop.' });
  }
});

// ============================================================================
// 3. Browse / Search Multiplayer Workshop Packs (Everyone's Published Setups!)
// ============================================================================

app.get('/api/workshop/list', async (req, res) => {
  try {
    const q = String(req.query.q || '').trim().toLowerCase();
    const sort = String(req.query.sort || 'newest');
    const limit = Math.min(100, Math.max(1, Number(req.query.limit) || 50));

    const snap = await db.collection(PACKS_COL)
      .orderBy('createdAt', 'desc')
      .limit(120)
      .get();

    let packs = [];
    snap.forEach((doc) => {
      const d = doc.data();
      if (!d || d.approved === false) return;
      packs.push({
        id: d.id || doc.id,
        name: d.name || 'Untitled Pack',
        description: d.description || '',
        authorName: d.authorName || 'Player',
        authorAccountId: d.authorAccountId || 0,
        itemSummary: d.itemSummary || 'QuickUi Pack',
        fileSizeBytes: d.fileSizeBytes || 0,
        downloads: d.downloads || 0,
        createdAt: d.createdAt || 0
      });
    });

    if (q) {
      packs = packs.filter((p) =>
        p.name.toLowerCase().includes(q) ||
        p.authorName.toLowerCase().includes(q) ||
        p.description.toLowerCase().includes(q)
      );
    }

    if (sort === 'downloads') {
      packs.sort((a, b) => (b.downloads - a.downloads) || (b.createdAt - a.createdAt));
    }

    return res.json({
      ok: true,
      packs: packs.slice(0, limit),
      total: packs.length
    });
  } catch (err) {
    console.error('[list] error:', err);
    return res.status(500).json({ ok: false, error: 'Failed to load Workshop setups.' });
  }
});

// ============================================================================
// 4. Download a .qui Pack from Workshop (+ Increment Download Count)
// ============================================================================

app.get('/api/workshop/download/:packId', async (req, res) => {
  try {
    const packId = String(req.params.packId || '').trim();
    if (!packId) return res.status(400).json({ ok: false, error: 'Missing packId.' });

    const packRef = db.collection(PACKS_COL).doc(packId);
    const packSnap = await packRef.get();
    if (!packSnap.exists) {
      return res.status(404).json({ ok: false, error: 'Workshop setup not found.' });
    }

    const packData = packSnap.data();
    const chunksSnap = await packRef.collection('chunks').orderBy('index', 'asc').get();
    let fullBase64 = '';
    chunksSnap.forEach((doc) => {
      const c = doc.data();
      if (c && typeof c.data === 'string') fullBase64 += c.data;
    });

    if (!fullBase64) {
      return res.status(404).json({ ok: false, error: 'Pack archive data missing.' });
    }

    // Increment downloads asynchronously (non-blocking)
    packRef.update({ downloads: (Number(packData.downloads) || 0) + 1 }).catch(() => {});
    if (packData.authorUserKey) {
      const uRef = db.collection(USERS_COL).doc(packData.authorUserKey);
      db.runTransaction(async (tx) => {
        const uSnap = await tx.get(uRef);
        if (uSnap.exists) {
          tx.update(uRef, { totalDownloads: (Number(uSnap.data().totalDownloads) || 0) + 1 });
        }
      }).catch(() => {});
    }

    const bin = Buffer.from(fullBase64, 'base64');
    res.setHeader('Content-Type', 'application/octet-stream');
    res.setHeader('X-QuickUi-Pack-Name', encodeURIComponent(packData.name || 'WorkshopPack'));
    res.setHeader('X-QuickUi-Pack-Author', encodeURIComponent(packData.authorName || 'Player'));
    return res.send(bin);
  } catch (err) {
    console.error('[download] error:', err);
    return res.status(500).json({ ok: false, error: 'Failed to download Workshop pack.' });
  }
});

// ============================================================================
// 5. Profile Workshop Points Counter (Used by Geometry Dash ProfilePage!)
// ============================================================================

app.get('/api/workshop/profile', async (req, res) => {
  try {
    const accountId = Number(req.query.accountId) || 0;
    const username = String(req.query.username || '').trim();

    let points = 0;
    let totalDownloads = 0;

    if (accountId > 0) {
      const snap = await db.collection(USERS_COL).doc(`acc_${accountId}`).get();
      if (snap.exists) {
        points = Number(snap.data().workshopPoints) || 0;
        totalDownloads = Number(snap.data().totalDownloads) || 0;
      }
    }
    if (points === 0 && username) {
      const snap = await db.collection(USERS_COL).doc(makeUserKey(0, username)).get();
      if (snap.exists) {
        points = Number(snap.data().workshopPoints) || 0;
        totalDownloads = Number(snap.data().totalDownloads) || 0;
      }
    }

    return res.json({
      ok: true,
      workshopPoints: points,
      totalDownloads
    });
  } catch (err) {
    console.error('[profile] error:', err);
    return res.status(500).json({ ok: false, workshopPoints: 0 });
  }
});

const PORT = Number(process.env.PORT) || 8080;
app.listen(PORT, '0.0.0.0', () => {
  console.log(`QuickUi Workshop API listening on port ${PORT} (project=${PROJECT_ID}, db=${DATABASE_ID})`);
});
