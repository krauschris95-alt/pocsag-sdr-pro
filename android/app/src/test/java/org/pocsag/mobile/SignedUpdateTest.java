package org.pocsag.mobile;

import org.junit.Test;
import static org.junit.Assert.*;
import java.util.Base64;
import java.util.Arrays;
import java.security.*;
import java.security.interfaces.RSAPublicKey;
import java.nio.charset.StandardCharsets;

public class SignedUpdateTest {
    @Test public void signedReleaseBindsNotesVersionAndDigest() throws Exception {
        KeyPairGenerator gen=KeyPairGenerator.getInstance("RSA");
        gen.initialize(3072);
        KeyPair kp=gen.generateKeyPair();
        byte[] n=((RSAPublicKey)kp.getPublic()).getModulus().toByteArray();
        Base64.Encoder enc=Base64.getUrlEncoder().withoutPadding();
        String key=enc.encodeToString(Arrays.copyOfRange(n,n.length-384,n.length));
        String digest="a".repeat(64), tag="mobile-v1.2.3";
        Signature sig=Signature.getInstance("SHA256withRSA");
        sig.initSign(kp.getPrivate());
        sig.update(("POCSAG1\n"+tag+"\nPOCSAG-SDR-Mobile-1.2.3.apk\n"+digest+"\nNouveautés").getBytes(StandardCharsets.UTF_8));
        String body="Nouveautés\r\n\r\nPOCSAG1 "+digest+" "+enc.encodeToString(sig.sign());
        assertEquals("1.2.3",new SignedUpdate(tag,body,key).version);
        assertThrows(SignatureException.class,()->new SignedUpdate(tag,body.replace(digest,"b".repeat(64)),key));
        assertThrows(SignatureException.class,()->new SignedUpdate(tag,body.replace("Nouveautés","Autre"),key));
        assertThrows(SignatureException.class,()->new SignedUpdate("mobile-v1.2.4",body,key));
        assertThrows(SignatureException.class,()->new SignedUpdate(tag,body,""));
    }
}
