/*
 * To change this license header, choose License Headers in Project Properties.
 * To change this template file, choose Tools | Templates
 * and open the template in the editor.
 */
package plugins.quorum.Libraries.Network;

import at.favre.lib.crypto.bcrypt.BCrypt;
import com.sun.net.httpserver.Headers;
import com.sun.net.httpserver.HttpExchange;
import java.io.ByteArrayInputStream;
import java.io.BufferedOutputStream;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.io.Reader;
import java.io.UnsupportedEncodingException;
import java.net.URI;
import java.net.URLEncoder;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.security.SecureRandom;
import java.util.Base64;
import java.util.Iterator;
import java.util.LinkedList;
import java.util.List;
import quorum.Libraries.Containers.ByteArray_;
import quorum.Libraries.Containers.HashTable;
import quorum.Libraries.Containers.HashTable_;
import quorum.Libraries.Containers.Iterator_;
import quorum.Libraries.Containers.List_;
import quorum.Libraries.Language.Object_;
import quorum.Libraries.Language.Types.Text;
import quorum.Libraries.Language.Types.Text_;

/**
 *
 * @author stefika
 */
public class NetworkExchange {
    public java.lang.Object me_ = null;
    private String ENCODING = "UTF-8";
    private HttpExchange exchange;
    private URI uri;
    // What HttpExchange.sendResponseHeaders takes as the length of an answer with no body.
    private static final long NO_BODY = -1;
    private static final char[] HEX_ARRAY = "0123456789ABCDEF".toCharArray();
        
    public void SendResponseHeaders(int code, String response) throws IOException {
        String resp2 = new String(response.getBytes(), ENCODING);
        exchange.sendResponseHeaders(code, resp2.getBytes().length);
    }

    public static String bytesToHex(byte[] bytes) {
        //https://stackoverflow.com/questions/9655181/how-to-convert-a-byte-array-to-a-hex-string-in-java
        char[] hexChars = new char[bytes.length * 2];
        for (int j = 0; j < bytes.length; j++) {
            int v = bytes[j] & 0xFF;
            hexChars[j * 2] = HEX_ARRAY[v >>> 4];
            hexChars[j * 2 + 1] = HEX_ARRAY[v & 0x0F];
        }
        return new String(hexChars);
    }
    public String GenerateSessionKey() {
        byte[] bytes = new byte[32];
        SecureRandom rand = new SecureRandom();
        rand.nextBytes(bytes);
        return bytesToHex(bytes);
    }

    public String GenerateResetKey() {
        byte[] bytes = new byte[25];
        SecureRandom rand = new SecureRandom();
        rand.nextBytes(bytes);
        return bytesToHex(bytes);
    }

    public HashTable_ GetResponseHeaders() {
        HashTable table = new HashTable();

        Headers headers = exchange.getResponseHeaders();
        for (String key : headers.keySet()) {
            List<String> strings = headers.get(key);
            Iterator<String> iterator = strings.iterator();
            quorum.Libraries.Containers.List list = new quorum.Libraries.Containers.List();
            while(iterator.hasNext()) {
                String next = iterator.next();
                Text text = new Text();
                text.SetValue(next);
                list.Add(text);
            }

            Text_ quorumKey = new Text();
            quorumKey.SetValue(key);
            table.Add(quorumKey, list);
        }
        return table;
    }

    public void SetResponseHeaders(HashTable_ table) {
        Headers headers = exchange.getResponseHeaders();
        headers.clear();
        Iterator_ iterator = table.GetKeyIterator();
        //the Quorum side promises <text, List<text>>
        while(iterator.HasNext()) {
            Text_ keyQ = (Text_) iterator.Next();
            List_ valueQ = (List_) table.GetValue(keyQ);
            String key = keyQ.GetValue();
            LinkedList<String> value = new LinkedList<String>();
            Iterator_ listIterator = valueQ.GetIterator();
            while(listIterator.HasNext()) {
                Text_ next = (Text_) listIterator.Next();
                value.add(next.GetValue());
            }
            headers.put(key, value);
        }
    }
    
    public void SendResponse(String response) throws IOException {
        response = new String(response.getBytes(), ENCODING);
        OutputStream body = exchange.getResponseBody();
        BufferedOutputStream out = new BufferedOutputStream(body);
        if(response == null) {
            response = "";
        }
        ByteArrayInputStream byteResponseStream = new ByteArrayInputStream(response.getBytes(ENCODING));

        byte [] buffer = new byte [1024];
        int count = 0;
        while ((count = byteResponseStream.read(buffer)) != -1) {
            out.write(buffer, 0, count);
        }
        out.close();
    }

    /**
     * Sends the status and the bytes as the whole answer, unchanged. The
     * headers must already be set.
     *
     * @param code the status, such as 200
     * @param response the bytes; an empty or undefined ByteArray sends no body
     * @throws IOException if the answer can't be sent
     */
    public void SendBinaryResponse(int code, ByteArray_ response) throws IOException {
        byte[] raw = plugins.quorum.Libraries.Containers.ByteArray.ToJavaBytes(response);
        long length = raw.length;
        if (raw.length == 0) {
            // A length of 0 would mean a body of unknown length.
            length = NO_BODY;
        }
        exchange.sendResponseHeaders(code, length);
        try (OutputStream out = exchange.getResponseBody()) {
            out.write(raw);
        }
    }

    public String HashPassword(String password) {
        String hash = BCrypt.with(BCrypt.Version.VERSION_2Y).hashToString(10, password.toCharArray());
        return hash;
    }

    public boolean VerifyPassword(String password, String hash) {
        BCrypt.Result result = BCrypt.verifyer().verify(password.toCharArray(), hash);
        return result.verified;
    }

    public String HashString(String algorithm, String value) {
        try {
            MessageDigest md = MessageDigest.getInstance(algorithm);

            // Always UTF-8, so every computer gives the same hash.
            byte[] digest = md.digest(value.getBytes(StandardCharsets.UTF_8));

            // Two digits for every byte, so zeros at the start are kept.
            StringBuilder hash = new StringBuilder(digest.length * 2);
            for (byte one : digest) {
                hash.append(String.format("%02x", one & 0xff));
            }
            return hash.toString();
        }

        // For specifying wrong message digest algorithms
        catch (NoSuchAlgorithmException e) {
            throw new RuntimeException(e);
        }
    }
    public String URLEncodeValue(String value) {
        try {
            return URLEncoder.encode(value, StandardCharsets.UTF_8.toString());
        } catch (UnsupportedEncodingException ex) {
            throw new RuntimeException(ex.getCause());
        }
    }

    public String Base64EncodeValue(String value) {
        return Base64.getEncoder().encodeToString(value.getBytes());
    }

    public HashTable_ GetHeaders() {
        HashTable table = new HashTable();

        Headers headers = exchange.getRequestHeaders();
        for (String key : headers.keySet()) {
            List<String> strings = headers.get(key);
            Iterator<String> iterator = strings.iterator();
            quorum.Libraries.Containers.List list = new quorum.Libraries.Containers.List();
            while(iterator.hasNext()) {
                String next = iterator.next();
                Text text = new Text();
                text.SetValue(next);
                list.Add(text);
            }

            Text_ quorumKey = new Text();
            quorumKey.SetValue(key);
            table.Add(quorumKey, list);
        }
        return table;
    }

    public HashTable_ GetParameters() throws UnsupportedEncodingException, IOException {
        return DecodeParameters(ReadRawParameters());
    }

    /**
     * Reads the values, unless there are too many. They are counted before
     * any is decoded or added to the table, which is slow when many names
     * have the same hash.
     *
     * @param most the most values to accept
     * @return the values by name, or null if there are more than that
     * @throws IOException if the request can't be read
     */
    public HashTable_ GetParameters(int most) throws UnsupportedEncodingException, IOException {
        String raw = ReadRawParameters();
        if (raw != null && CountParameters(raw) > most) {
            return null;
        }
        return DecodeParameters(raw);
    }

    /**
     * Counts the values in a query or form, without decoding them.
     *
     * @param raw the query or form, as sent
     * @return how many values it has
     */
    private static int CountParameters(String raw) {
        if (raw.isEmpty()) {
            return 0;
        }
        int count = 1;
        for (int i = 0; i < raw.length(); i++) {
            if (raw.charAt(i) == '&') {
                count++;
            }
        }
        return count;
    }

    /**
     * Reads a form's body, or the address's query if it isn't a form.
     *
     * @return the values as sent, still encoded, or null if there are none
     * @throws IOException if the request can't be read
     */
    private String ReadRawParameters() throws IOException {
        boolean urlencdoded = false;
        List<String> list = exchange.getRequestHeaders().get("Content-type");
        if(list != null && list.size() > 0) {
            String type = list.get(0);
            if(type.startsWith("application/x-www-form-urlencoded"))
            {
                urlencdoded = true;
            }
        }
        String rawQuery = "";
        if(urlencdoded) {
            InputStream requestBody = exchange.getRequestBody();
            StringBuilder textBuilder = new StringBuilder();
            try (Reader reader = new BufferedReader(new InputStreamReader
              (requestBody, Charset.forName(StandardCharsets.UTF_8.name())))) {
                int c = 0;
                while ((c = reader.read()) != -1) {
                    textBuilder.append((char) c);
                }
            }
            
            requestBody.close();
            rawQuery = textBuilder.toString();
        } else {
            rawQuery = uri.getRawQuery();
        }
        return rawQuery;
    }

    /**
     * Decodes the values and puts them in a table, by name.
     *
     * @param rawQuery the values as sent, or null if there are none
     * @return the values by name
     */
    private HashTable_ DecodeParameters(String rawQuery) throws UnsupportedEncodingException {
        HashTable table = new HashTable();
        if(rawQuery == null) {
            return table;
        }
        String[] params = rawQuery.split("&");
        for(int i = 0; i < params.length; i++) {
            String[] split = params[i].split("=");
            Text left = new Text();
            Text right = new Text();

            left.SetValue(java.net.URLDecoder.decode(split[0], ENCODING));
            if(split.length > 1) {
                right.SetValue(java.net.URLDecoder.decode(split[1], ENCODING));
            }
            table.Add(left, right);
        }
        return table;
    }
    
    public String GetQuery() {
        return uri.getQuery();
    }

    public String GetPath() {
        return uri.getPath();
    }
    
    public String GetHost() {
        return exchange.getRemoteAddress().toString();
    }
    
    public int GetPort() {
        return uri.getPort();
    }
    
    public String GetAuthority() {
        return uri.getAuthority();
    }
    
    /**
     * @return the exchange
     */
    public HttpExchange getExchange() {
        return exchange;
    }

    /**
     * @param exchange the exchange to set
     */
    public void setExchange(HttpExchange exchange) {
        this.exchange = exchange;
        uri = exchange.getRequestURI();
    }
}
