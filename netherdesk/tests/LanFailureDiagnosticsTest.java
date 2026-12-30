package cn.crossdesk.mobile;
final class LanFailureDiagnosticsTest {
    static void check(boolean passed) { if(!passed) throw new AssertionError(); }
    public static void main(String[] args) {
        String ipv4=LanFailureDiagnostics.report("10.125.182.16:52888","tcp_or_tls_failed",43,false,"wifi");
        check(ipv4.contains("address_family=ipv4")&&ipv4.contains("port=52888")&&ipv4.contains("code=tcp_or_tls_failed"));
        check(!ipv4.contains("10.125.182.16"));
        String v6=LanFailureDiagnostics.report("[fe80::dead:beef%4]:52888","udp_negotiation_timeout",52,false,"cellular");
        check(v6.contains("address_family=ipv6")&&!v6.contains("dead:beef"));
        String poison=LanFailureDiagnostics.report("user-secret.example:65536","secret-password",0,false,"SSID:secret");
        check(poison.contains("address_family=name")&&poison.contains("port=0")&&poison.contains("code=unknown"));
        check(!poison.contains("secret")&&poison.contains("system_default_transport=unavailable"));
        String trust=LanFailureDiagnostics.hint("trust_required",true);
        check(trust.contains("配对")&&LanFailureDiagnostics.hint("trust_required",false).contains("not trusted"));
        check(LanFailureDiagnostics.hint("remote_closed",true).contains("可信"));
        check(LanFailureDiagnostics.code(null).equals("unknown"));
        check(LanFailureDiagnostics.report("",null,-1,false,null).contains("elapsed_ms=0"));
        System.out.println("PASS: code messages, v4/v6/name/port, no address or arbitrary values, trust guidance");
    }
}
