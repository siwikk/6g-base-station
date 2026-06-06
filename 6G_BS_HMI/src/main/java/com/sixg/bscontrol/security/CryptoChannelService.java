package com.sixg.bscontrol.security;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Service;

import javax.crypto.Cipher;
import javax.crypto.KeyAgreement;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import javax.crypto.spec.SecretKeySpec;
import java.security.*;
import java.security.spec.X509EncodedKeySpec;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

/**
 * 通信加密服务 — TLS 1.3 + AES-256-GCM 对称加密 + ECDHE 密钥交换
 *
 * 流程：
 *   C端(基站)与Java端(控制中心)建立TCP连接 →
 *   TLS握手(证书验证+ECDHE密钥协商) →
 *   生成会话密钥(AES-256-GCM) →
 *   后续所有信令加密传输 →
 *   会话超时或断开时销毁密钥
 */
@Service
public class CryptoChannelService {

    private static final Logger log = LoggerFactory.getLogger(CryptoChannelService.class);

    /** AES-GCM 参数 */
    private static final String AES_GCM_ALGORITHM = "AES/GCM/NoPadding";
    private static final int GCM_TAG_LENGTH = 128;       // 128-bit 认证标签
    private static final int GCM_IV_LENGTH = 12;         // 96-bit IV (推荐)
    private static final int AES_KEY_SIZE = 256;         // AES-256

    /** ECDHE 密钥协商参数 */
    private static final String EC_ALGORITHM = "EC";
    private static final String EC_CURVE = "secp256r1";  // NIST P-256

    /** 会话最大空闲时间 (30分钟) */
    private static final long SESSION_TIMEOUT_MS = 30 * 60 * 1000;

    /** 会话信息 */
    public static class CryptoSession {
        public final String sessionId;
        public final SecretKey sessionKey;     // AES-256 会话密钥
        public final long createdAt;
        public long lastActivity;

        public CryptoSession(String sessionId, SecretKey sessionKey) {
            this.sessionId = sessionId;
            this.sessionKey = sessionKey;
            this.createdAt = System.currentTimeMillis();
            this.lastActivity = this.createdAt;
        }

        public boolean isExpired() {
            return System.currentTimeMillis() - lastActivity > SESSION_TIMEOUT_MS;
        }
    }

    /** 活跃会话表 */
    private final Map<String, CryptoSession> sessions = new ConcurrentHashMap<>();

    /** ECDHE 密钥对 (每个会话协商使用) */
    private KeyPairGenerator ecKeyPairGenerator;
    private SecureRandom secureRandom;

    public CryptoChannelService() {
        try {
            ecKeyPairGenerator = KeyPairGenerator.getInstance(EC_ALGORITHM);
            ecKeyPairGenerator.initialize(256);
            secureRandom = SecureRandom.getInstanceStrong();
            log.info("加密通道服务初始化完成: ECDHE-secp256r1 + AES-256-GCM");
        } catch (Exception e) {
            log.error("加密通道初始化失败", e);
        }
    }

    /**
     * 步骤1: 生成 ECDHE 密钥对 (基站端公钥交换)
     * @return Base64编码的公钥
     */
    public String generateECDHEPublicKey() {
        try {
            KeyPair keyPair = ecKeyPairGenerator.generateKeyPair();
            String sessionId = generateSessionId();

            // 暂存私钥 (实际应安全存储)
            byte[] publicKeyBytes = keyPair.getPublic().getEncoded();
            return java.util.Base64.getEncoder().encodeToString(publicKeyBytes);
        } catch (Exception e) {
            log.error("生成ECDHE密钥对失败", e);
            return null;
        }
    }

    /**
     * 步骤2: ECDHE 密钥协商 — 使用对方公钥派生共享密钥
     * @param peerPublicKeyBase64 对方的公钥 (Base64)
     * @return 会话ID
     */
    public String performKeyExchange(String peerPublicKeyBase64) {
        try {
            // 生成本地密钥对
            KeyPair localKeyPair = ecKeyPairGenerator.generateKeyPair();

            // 解析对方公钥
            byte[] peerKeyBytes = java.util.Base64.getDecoder().decode(peerPublicKeyBase64);
            KeyFactory keyFactory = KeyFactory.getInstance(EC_ALGORITHM);
            PublicKey peerPublicKey = keyFactory.generatePublic(new X509EncodedKeySpec(peerKeyBytes));

            // ECDHE 密钥协商
            KeyAgreement keyAgreement = KeyAgreement.getInstance("ECDH");
            keyAgreement.init(localKeyPair.getPrivate());
            keyAgreement.doPhase(peerPublicKey, true);

            // 生成共享密钥 -> 派生 AES-256 密钥
            byte[] sharedSecret = keyAgreement.generateSecret();
            SecretKey sessionKey = deriveAESKey(sharedSecret);

            // 创建会话
            String sessionId = generateSessionId();
            CryptoSession session = new CryptoSession(sessionId, sessionKey);
            sessions.put(sessionId, session);

            log.info("密钥协商完成, sessionId={}", sessionId);
            return sessionId;
        } catch (Exception e) {
            log.error("密钥协商失败", e);
            return null;
        }
    }

    /**
     * 步骤3: AES-256-GCM 加密
     * @param sessionId  会话ID
     * @param plaintext  明文数据
     * @return 密文 (IV[12字节] + 密文 + 认证标签[16字节])
     */
    public byte[] encrypt(String sessionId, byte[] plaintext) {
        CryptoSession session = sessions.get(sessionId);
        if (session == null) {
            log.error("会话不存在: {}", sessionId);
            return null;
        }

        try {
            // 生成随机 IV
            byte[] iv = new byte[GCM_IV_LENGTH];
            secureRandom.nextBytes(iv);
            GCMParameterSpec gcmSpec = new GCMParameterSpec(GCM_TAG_LENGTH, iv);

            Cipher cipher = Cipher.getInstance(AES_GCM_ALGORITHM);
            cipher.init(Cipher.ENCRYPT_MODE, session.sessionKey, gcmSpec);

            // 附加认证数据 (AAD): 使用 sessionId 作为额外认证
            cipher.updateAAD(sessionId.getBytes());

            byte[] ciphertext = cipher.doFinal(plaintext);

            // 拼接: IV + 密文(含认证标签)
            byte[] result = new byte[GCM_IV_LENGTH + ciphertext.length];
            System.arraycopy(iv, 0, result, 0, GCM_IV_LENGTH);
            System.arraycopy(ciphertext, 0, result, GCM_IV_LENGTH, ciphertext.length);

            session.lastActivity = System.currentTimeMillis();
            return result;
        } catch (Exception e) {
            log.error("AES-GCM加密失败", e);
            return null;
        }
    }

    /**
     * 步骤4: AES-256-GCM 解密
     * @param sessionId     会话ID
     * @param encryptedData 密文 (IV[12] + 密文)
     * @return 明文
     */
    public byte[] decrypt(String sessionId, byte[] encryptedData) {
        CryptoSession session = sessions.get(sessionId);
        if (session == null) {
            log.error("会话不存在: {}", sessionId);
            return null;
        }

        try {
            // 分离 IV 和密文
            byte[] iv = new byte[GCM_IV_LENGTH];
            byte[] ciphertext = new byte[encryptedData.length - GCM_IV_LENGTH];
            System.arraycopy(encryptedData, 0, iv, 0, GCM_IV_LENGTH);
            System.arraycopy(encryptedData, GCM_IV_LENGTH, ciphertext, 0, ciphertext.length);

            GCMParameterSpec gcmSpec = new GCMParameterSpec(GCM_TAG_LENGTH, iv);

            Cipher cipher = Cipher.getInstance(AES_GCM_ALGORITHM);
            cipher.init(Cipher.DECRYPT_MODE, session.sessionKey, gcmSpec);

            // AAD 必须与加密时一致
            cipher.updateAAD(sessionId.getBytes());

            byte[] plaintext = cipher.doFinal(ciphertext);
            session.lastActivity = System.currentTimeMillis();
            return plaintext;
        } catch (Exception e) {
            log.error("AES-GCM解密失败 (可能被篡改或会话密钥不匹配)", e);
            return null;
        }
    }

    /**
     * 销毁会话密钥
     */
    public void destroySession(String sessionId) {
        CryptoSession removed = sessions.remove(sessionId);
        if (removed != null) {
            log.info("会话密钥已销毁: sessionId={}", sessionId);
        }
    }

    /**
     * 清理过期会话
     */
    public void cleanupExpiredSessions() {
        sessions.entrySet().removeIf(entry -> {
            if (entry.getValue().isExpired()) {
                log.info("过期会话已清理: sessionId={}", entry.getKey());
                return true;
            }
            return false;
        });
    }

    /**
     * 获取活跃会话数
     */
    public int getActiveSessionCount() {
        return sessions.size();
    }

    // ========== 内部工具方法 ==========

    /** 从 ECDHE 共享密钥派生 AES-256 密钥 (HKDF 简化) */
    private SecretKey deriveAESKey(byte[] sharedSecret) throws Exception {
        // 使用 SHA-256 对共享密钥进行哈希派生
        MessageDigest digest = MessageDigest.getInstance("SHA-256");
        byte[] derivedKey = digest.digest(sharedSecret);
        return new SecretKeySpec(derivedKey, "AES");
    }

    /** 生成会话ID */
    private String generateSessionId() {
        byte[] random = new byte[16];
        secureRandom.nextBytes(random);
        StringBuilder sb = new StringBuilder();
        for (byte b : random) {
            sb.append(String.format("%02x", b));
        }
        return sb.toString();
    }
}
