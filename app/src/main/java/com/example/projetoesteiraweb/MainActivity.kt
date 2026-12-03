package com.example.projetoesteiraweb

import android.os.Bundle
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.*
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.projetoesteiraweb.ui.theme.ProjetoEsteiraWebTheme
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder

data class RegistroSeparacao(
    val cor: String,
    val hora: String,
    val numeroItem: Int
)

data class ResumoDiaBD(
    val data: String,
    val total: Int,
    val vermelho: Int,
    val verde: Int
)

// Requisição HTTP segura com timeout de 5 segundos para evitar travamento em oscilação de Wi-Fi
suspend fun buscarJsonComTimeout(urlString: String): Pair<JSONObject, Long> = withContext(Dispatchers.IO) {
    val inicio = System.currentTimeMillis()
    val url = URL(urlString)
    val conexao = (url.openConnection() as HttpURLConnection).apply {
        requestMethod = "GET"
        connectTimeout = 5000
        readTimeout = 5000
    }
    try {
        val texto = conexao.inputStream.bufferedReader().use { it.readText() }
        val latencia = System.currentTimeMillis() - inicio
        Pair(JSONObject(texto), latencia)
    } finally {
        conexao.disconnect()
    }
}

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // Mantém a tela do tablet sempre ligada durante o monitoramento da esteira
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        enableEdgeToEdge()
        setContent {
            ProjetoEsteiraWebTheme {
                AppEsteiraPrincipal()
            }
        }
    }
}

@Composable
fun AppEsteiraPrincipal() {
    var telaHistoricoAberta by remember { mutableStateOf(false) }

    if (telaHistoricoAberta) {
        TelaHistoricoBanco(
            aoVoltar = { telaHistoricoAberta = false }
        )
    } else {
        DashboardEsteiraModerno(
            aoAbrirHistorico = { telaHistoricoAberta = true }
        )
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun DashboardEsteiraModerno(aoAbrirHistorico: () -> Unit) {
    val apiUrl = "https://cshceo6mvxl5u377ipze5bftfe0hqmyp.lambda-url.us-east-1.on.aws/"

    var dataAtual by remember { mutableStateOf("--/--/----") }
    var totalSeparado by remember { mutableIntStateOf(0) }
    var totalAnterior by remember { mutableIntStateOf(0) }
    var vermelho by remember { mutableIntStateOf(0) }
    var verde by remember { mutableIntStateOf(0) }
    var ultimaCor by remember { mutableStateOf("-") }
    var ultimaHora by remember { mutableStateOf("--:--:--") }
    var latenciaMs by remember { mutableLongStateOf(0L) }
    var historico by remember { mutableStateOf<List<RegistroSeparacao>>(emptyList()) }
    var erro by remember { mutableStateOf<String?>(null) }
    var destaqueNovaPeca by remember { mutableStateOf(false) }

    val infiniteTransition = rememberInfiniteTransition(label = "pulse")
    val pulseAlpha by infiniteTransition.animateFloat(
        initialValue = 1f,
        targetValue = 0.25f,
        animationSpec = infiniteRepeatable(
            animation = tween(900, easing = FastOutSlowInEasing),
            repeatMode = RepeatMode.Reverse
        ),
        label = "alpha"
    )

    // Pisca a borda do card de última leitura quando entra uma tampa nova
    LaunchedEffect(totalSeparado) {
        if (totalSeparado > totalAnterior && totalAnterior > 0) {
            destaqueNovaPeca = true
            delay(1000)
            destaqueNovaPeca = false
        }
        totalAnterior = totalSeparado
    }

    LaunchedEffect(Unit) {
        while (true) {
            try {
                val (json, latencia) = buscarJsonComTimeout(apiUrl)
                latenciaMs = latencia
                dataAtual = json.optString("data", "--/--/----")
                totalSeparado = json.optInt("tampas_passadas", 0)
                vermelho = json.optInt("vermelho", 0)
                verde = json.optInt("verde", 0)
                ultimaCor = json.optString("ultima_cor", "-")
                ultimaHora = json.optString("ultima_hora", "--:--:--")

                val listaArray = json.optJSONArray("historico")
                val novaLista = mutableListOf<RegistroSeparacao>()
                if (listaArray != null) {
                    for (i in 0 until listaArray.length()) {
                        val item = listaArray.getJSONObject(i)
                        novaLista.add(
                            RegistroSeparacao(
                                cor = item.optString("cor", "-"),
                                hora = item.optString("hora", "--:--:--"),
                                numeroItem = item.optInt("tampas_passadas", 0)
                            )
                        )
                    }
                }
                historico = novaLista
                erro = null
            } catch (e: Exception) {
                erro = "Sem conexão com AWS: ${e.message ?: "Timeout"}"
            }
            delay(3000)
        }
    }

    val totalCores = (vermelho + verde).coerceAtLeast(1)
    val pctVermelho = if (vermelho + verde > 0) (vermelho * 100) / totalCores else 0
    val pctVerde = if (vermelho + verde > 0) (verde * 100) / totalCores else 0

    val bgEscuro = Color(0xFF060D0B)
    val cardEscuro = Color(0xFF0D1D19)
    val bordaSutil = Color(0xFF1C3830)
    val bordaUltimaLeitura by animateColorAsState(
        targetValue = if (destaqueNovaPeca) Color(0xFF34D399) else bordaSutil,
        animationSpec = tween(300),
        label = "bordaUltima"
    )

    Scaffold(
        containerColor = bgEscuro,
        topBar = {
            TopAppBar(
                title = {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Text(
                                    "ESTEIRA SELETORA IoT",
                                    color = Color.White,
                                    fontSize = 18.sp,
                                    fontWeight = FontWeight.ExtraBold,
                                    letterSpacing = 0.8.sp
                                )
                                Spacer(modifier = Modifier.width(8.dp))
                                Surface(
                                    color = Color(0xFF38BDF8).copy(alpha = 0.14f),
                                    shape = RoundedCornerShape(6.dp),
                                    border = BorderStroke(1.dp, Color(0xFF38BDF8).copy(alpha = 0.35f))
                                ) {
                                    Text(
                                        "ESP32-S3",
                                        color = Color(0xFF38BDF8),
                                        fontFamily = FontFamily.Monospace,
                                        fontSize = 10.sp,
                                        fontWeight = FontWeight.Bold,
                                        modifier = Modifier.padding(horizontal = 6.dp, vertical = 2.dp)
                                    )
                                }
                            }
                            Text(
                                "AWS IoT Core • Supervisório & Telemetria Embarcada",
                                color = Color(0xFF94A3B8),
                                fontSize = 11.sp
                            )
                        }
                    }
                },
                actions = {
                    if (erro == null && latenciaMs > 0) {
                        Surface(
                            color = cardEscuro,
                            shape = RoundedCornerShape(8.dp),
                            border = BorderStroke(1.dp, bordaSutil),
                            modifier = Modifier.padding(end = 8.dp)
                        ) {
                            Text(
                                text = "${latenciaMs}ms",
                                color = Color(0xFF94A3B8),
                                fontFamily = FontFamily.Monospace,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 8.dp, vertical = 5.dp)
                            )
                        }
                    }

                    Surface(
                        color = if (erro == null) Color(0xFF064E3B) else Color(0xFF7F1D1D),
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(
                            1.dp,
                            if (erro == null) Color(0xFF34D399).copy(alpha = 0.4f) else Color(0xFFF87171)
                        ),
                        modifier = Modifier.padding(end = 14.dp)
                    ) {
                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)
                        ) {
                            Box(
                                modifier = Modifier
                                    .size(7.dp)
                                    .alpha(if (erro == null) pulseAlpha else 1f)
                                    .background(
                                        if (erro == null) Color(0xFF34D399) else Color(0xFFF87171),
                                        CircleShape
                                    )
                            )
                            Spacer(modifier = Modifier.width(6.dp))
                            Text(
                                text = if (erro == null) "ONLINE" else "OFFLINE",
                                color = Color.White,
                                fontFamily = FontFamily.Monospace,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold
                            )
                        }
                    }
                },
                colors = TopAppBarDefaults.topAppBarColors(containerColor = bgEscuro)
            )
        }
    ) { paddingValues ->
        BoxWithConstraints(
            modifier = Modifier
                .fillMaxSize()
                .padding(paddingValues)
                .padding(horizontal = 16.dp)
        ) {
            val isTabletLandscape = maxWidth >= 650.dp

            if (isTabletLandscape) {
                // MODO TABLET (DUAS COLUNAS LADO A LADO)
                Row(
                    modifier = Modifier.fillMaxSize(),
                    horizontalArrangement = Arrangement.spacedBy(16.dp)
                ) {
                    // Coluna Esquerda: Contadores principais e proporção
                    LazyColumn(
                        modifier = Modifier
                            .weight(1.1f)
                            .fillMaxHeight(),
                        verticalArrangement = Arrangement.spacedBy(12.dp)
                    ) {
                        if (erro != null) {
                            item { CardErroRede(erro!!) }
                        }
                        item { BarraStatusTelemetria(dataAtual, ultimaHora, cardEscuro, bordaSutil) }
                        item {
                            CardTotalSeparacoes(
                                totalSeparado = totalSeparado,
                                vermelho = vermelho,
                                verde = verde,
                                pctVermelho = pctVermelho,
                                pctVerde = pctVerde
                            )
                        }
                        item {
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.spacedBy(12.dp)
                            ) {
                                CardCorDestaque(
                                    modifier = Modifier.weight(1f),
                                    titulo = "CANAL VERMELHO",
                                    subtitulo = "Servo 01 • Desvio A",
                                    valor = vermelho.toString(),
                                    porcentagem = "$pctVermelho%",
                                    corPrincipal = Color(0xFFEF4444),
                                    corFundo = Color(0xFF2A1215)
                                )
                                CardCorDestaque(
                                    modifier = Modifier.weight(1f),
                                    titulo = "CANAL VERDE",
                                    subtitulo = "Servo 02 • Desvio B",
                                    valor = verde.toString(),
                                    porcentagem = "$pctVerde%",
                                    corPrincipal = Color(0xFF10B981),
                                    corFundo = Color(0xFF0A291E)
                                )
                            }
                        }
                        item { Spacer(modifier = Modifier.height(12.dp)) }
                    }

                    // Coluna Direita: Última classificação, log ao vivo e acesso ao DynamoDB
                    LazyColumn(
                        modifier = Modifier
                            .weight(0.9f)
                            .fillMaxHeight(),
                        verticalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        item {
                            CardUltimaClassificacao(
                                ultimaCor = ultimaCor,
                                ultimaHora = ultimaHora,
                                cardEscuro = cardEscuro,
                                corBorda = bordaUltimaLeitura
                            )
                        }
                        item {
                            Text(
                                "ÚLTIMAS 5 SEPARAÇÕES (TEMPO REAL)",
                                color = Color(0xFF94A3B8),
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                letterSpacing = 1.sp,
                                modifier = Modifier.padding(top = 2.dp)
                            )
                        }
                        if (historico.isEmpty()) {
                            item { CardAguardandoLeitura(cardEscuro, bordaSutil) }
                        } else {
                            items(historico.take(5)) { item ->
                                ItemHistoricoCard(item, cardEscuro, bordaSutil)
                            }
                        }
                        item {
                            BotaoAcessoDynamoDB(aoAbrirHistorico)
                            Spacer(modifier = Modifier.height(12.dp))
                        }
                    }
                }
            } else {
                // MODO RETRATO / CELULAR (UMA COLUNA)
                LazyColumn(
                    modifier = Modifier.fillMaxSize(),
                    verticalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    if (erro != null) {
                        item { CardErroRede(erro!!) }
                    }
                    item { BarraStatusTelemetria(dataAtual, ultimaHora, cardEscuro, bordaSutil) }
                    item {
                        CardTotalSeparacoes(
                            totalSeparado = totalSeparado,
                            vermelho = vermelho,
                            verde = verde,
                            pctVermelho = pctVermelho,
                            pctVerde = pctVerde
                        )
                    }
                    item {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(12.dp)
                        ) {
                            CardCorDestaque(
                                modifier = Modifier.weight(1f),
                                titulo = "CANAL VERMELHO",
                                subtitulo = "Servo 01",
                                valor = vermelho.toString(),
                                porcentagem = "$pctVermelho%",
                                corPrincipal = Color(0xFFEF4444),
                                corFundo = Color(0xFF2A1215)
                            )
                            CardCorDestaque(
                                modifier = Modifier.weight(1f),
                                titulo = "CANAL VERDE",
                                subtitulo = "Servo 02",
                                valor = verde.toString(),
                                porcentagem = "$pctVerde%",
                                corPrincipal = Color(0xFF10B981),
                                corFundo = Color(0xFF0A291E)
                            )
                        }
                    }
                    item {
                        CardUltimaClassificacao(
                            ultimaCor = ultimaCor,
                            ultimaHora = ultimaHora,
                            cardEscuro = cardEscuro,
                            corBorda = bordaUltimaLeitura
                        )
                    }
                    item {
                        Text(
                            "ÚLTIMAS 5 SEPARAÇÕES",
                            color = Color(0xFF94A3B8),
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            letterSpacing = 1.sp,
                            modifier = Modifier.padding(top = 4.dp)
                        )
                    }
                    if (historico.isEmpty()) {
                        item { CardAguardandoLeitura(cardEscuro, bordaSutil) }
                    } else {
                        items(historico.take(5)) { item ->
                            ItemHistoricoCard(item, cardEscuro, bordaSutil)
                        }
                    }
                    item {
                        BotaoAcessoDynamoDB(aoAbrirHistorico)
                        Spacer(modifier = Modifier.height(20.dp))
                    }
                }
            }
        }
    }
}

@Composable
fun CardErroRede(mensagem: String) {
    Surface(
        color = Color(0xFF450A0A),
        shape = RoundedCornerShape(10.dp),
        border = BorderStroke(1.dp, Color(0xFFEF4444)),
        modifier = Modifier.fillMaxWidth()
    ) {
        Text(
            text = mensagem,
            color = Color(0xFFFCA5A5),
            fontFamily = FontFamily.Monospace,
            fontSize = 12.sp,
            modifier = Modifier.padding(10.dp)
        )
    }
}

@Composable
fun BarraStatusTelemetria(dataAtual: String, ultimaHora: String, cardEscuro: Color, bordaSutil: Color) {
    Surface(
        color = cardEscuro,
        shape = RoundedCornerShape(10.dp),
        border = BorderStroke(1.dp, bordaSutil),
        modifier = Modifier.fillMaxWidth()
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 14.dp, vertical = 10.dp),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                "DATA: $dataAtual",
                color = Color(0xFFCBD5E1),
                fontFamily = FontFamily.Monospace,
                fontSize = 12.sp,
                fontWeight = FontWeight.SemiBold
            )
            Text(
                "SYNC: $ultimaHora",
                color = Color(0xFF34D399),
                fontFamily = FontFamily.Monospace,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold
            )
        }
    }
}

@Composable
fun CardTotalSeparacoes(
    totalSeparado: Int,
    vermelho: Int,
    verde: Int,
    pctVermelho: Int,
    pctVerde: Int
) {
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(16.dp))
            .background(
                Brush.linearGradient(
                    colors = listOf(Color(0xFF122621), Color(0xFF0A1714))
                )
            )
            .padding(20.dp)
    ) {
        Column {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "TOTAL DE PEÇAS CLASSIFICADAS",
                    color = Color(0xFF94A3B8),
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    letterSpacing = 1.sp
                )
                Surface(
                    color = Color(0xFF047857).copy(alpha = 0.30f),
                    shape = RoundedCornerShape(6.dp)
                ) {
                    Text(
                        "EFICIÊNCIA 100%",
                        color = Color(0xFF34D399),
                        fontFamily = FontFamily.Monospace,
                        fontSize = 10.sp,
                        fontWeight = FontWeight.Bold,
                        modifier = Modifier.padding(horizontal = 8.dp, vertical = 3.dp)
                    )
                }
            }

            Spacer(modifier = Modifier.height(6.dp))

            Text(
                text = totalSeparado.toString(),
                color = Color.White,
                fontFamily = FontFamily.Monospace,
                fontSize = 46.sp,
                fontWeight = FontWeight.Black
            )

            Spacer(modifier = Modifier.height(14.dp))

            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(10.dp)
                    .clip(CircleShape)
                    .background(Color(0xFF1F3A32))
            ) {
                if (vermelho > 0) {
                    Box(
                        modifier = Modifier
                            .weight(vermelho.toFloat())
                            .fillMaxHeight()
                            .background(Color(0xFFEF4444))
                    )
                }
                if (verde > 0) {
                    Box(
                        modifier = Modifier
                            .weight(verde.toFloat())
                            .fillMaxHeight()
                            .background(Color(0xFF10B981))
                    )
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Text(
                    "Vermelho: $pctVermelho%",
                    color = Color(0xFFFCA5A5),
                    fontFamily = FontFamily.Monospace,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold
                )
                Text(
                    "Verde: $pctVerde%",
                    color = Color(0xFF6EE7B7),
                    fontFamily = FontFamily.Monospace,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold
                )
            }
        }
    }
}

@Composable
fun CardUltimaClassificacao(
    ultimaCor: String,
    ultimaHora: String,
    cardEscuro: Color,
    corBorda: Color
) {
    Surface(
        color = cardEscuro,
        shape = RoundedCornerShape(14.dp),
        border = BorderStroke(1.5.dp, corBorda)
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 14.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                BadgeCorModerno(ultimaCor, tamanho = 36)
                Spacer(modifier = Modifier.width(12.dp))
                Column {
                    Text(
                        "ÚLTIMA LEITURA TCS34725",
                        color = Color(0xFF94A3B8),
                        fontSize = 10.sp,
                        fontWeight = FontWeight.Bold
                    )
                    Text(
                        nomeCor(ultimaCor),
                        color = Color.White,
                        fontSize = 16.sp,
                        fontWeight = FontWeight.Bold
                    )
                }
            }
            Surface(
                color = Color(0xFF060D0B),
                shape = RoundedCornerShape(6.dp)
            ) {
                Text(
                    ultimaHora,
                    color = Color(0xFFE2E8F0),
                    fontFamily = FontFamily.Monospace,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Bold,
                    modifier = Modifier.padding(horizontal = 9.dp, vertical = 5.dp)
                )
            }
        }
    }
}

@Composable
fun CardAguardandoLeitura(cardEscuro: Color, bordaSutil: Color) {
    Surface(
        color = cardEscuro,
        shape = RoundedCornerShape(12.dp),
        border = BorderStroke(1.dp, bordaSutil),
        modifier = Modifier.fillMaxWidth()
    ) {
        Text(
            "Aguardando leitura óptica do sensor na esteira...",
            color = Color(0xFF94A3B8),
            fontSize = 13.sp,
            modifier = Modifier.padding(18.dp)
        )
    }
}

@Composable
fun ItemHistoricoCard(item: RegistroSeparacao, cardEscuro: Color, bordaSutil: Color) {
    Surface(
        color = cardEscuro,
        shape = RoundedCornerShape(10.dp),
        border = BorderStroke(1.dp, bordaSutil)
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp, vertical = 10.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                BadgeCorModerno(item.cor, tamanho = 30)
                Spacer(modifier = Modifier.width(10.dp))
                Column {
                    Text(
                        nomeCor(item.cor),
                        color = Color.White,
                        fontWeight = FontWeight.SemiBold,
                        fontSize = 14.sp
                    )
                    Text(
                        "SEQ #${item.numeroItem} • Classificado",
                        fontFamily = FontFamily.Monospace,
                        fontSize = 11.sp,
                        color = Color(0xFF94A3B8)
                    )
                }
            }
            Text(
                item.hora,
                color = Color(0xFFCBD5E1),
                fontFamily = FontFamily.Monospace,
                fontSize = 12.sp,
                fontWeight = FontWeight.Medium
            )
        }
    }
}

@Composable
fun BotaoAcessoDynamoDB(aoAbrirHistorico: () -> Unit) {
    Spacer(modifier = Modifier.height(4.dp))
    Surface(
        onClick = aoAbrirHistorico,
        color = Color(0xFF065F46),
        shape = RoundedCornerShape(12.dp),
        border = BorderStroke(1.dp, Color(0xFF10B981)),
        modifier = Modifier.fillMaxWidth()
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 16.dp, vertical = 14.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(
                    modifier = Modifier
                        .size(32.dp)
                        .background(Color(0xFF059669), RoundedCornerShape(8.dp)),
                    contentAlignment = Alignment.Center
                ) {
                    Text(
                        "BD",
                        color = Color.White,
                        fontFamily = FontFamily.Monospace,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.ExtraBold
                    )
                }
                Spacer(modifier = Modifier.width(12.dp))
                Column {
                    Text(
                        "HISTÓRICO POR DATA",
                        color = Color.White,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold
                    )
                    Text(
                        "Consultar registros no Amazon DynamoDB",
                        color = Color(0xFFA7F3D0),
                        fontSize = 11.sp
                    )
                }
            }
            Text(
                "→",
                color = Color.White,
                fontSize = 18.sp,
                fontWeight = FontWeight.Bold
            )
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun TelaHistoricoBanco(aoVoltar: () -> Unit) {
    val apiHistoricoUrl = "https://f4fefanan7o6rand2avfjmnwde0iaego.lambda-url.us-east-1.on.aws/"

    var diasDisponiveis by remember { mutableStateOf<List<ResumoDiaBD>>(emptyList()) }
    var dataSelecionada by remember { mutableStateOf<String?>(null) }
    var totalDia by remember { mutableIntStateOf(0) }
    var vermelhoDia by remember { mutableIntStateOf(0) }
    var verdeDia by remember { mutableIntStateOf(0) }
    var historicoDia by remember { mutableStateOf<List<RegistroSeparacao>>(emptyList()) }
    var carregando by remember { mutableStateOf(true) }
    var erro by remember { mutableStateOf<String?>(null) }
    var gatilhoAtualizacao by remember { mutableIntStateOf(0) }

    LaunchedEffect(dataSelecionada, gatilhoAtualizacao) {
        carregando = true
        try {
            val urlConsulta = if (dataSelecionada != null) {
                "$apiHistoricoUrl?data=${URLEncoder.encode(dataSelecionada, "UTF-8")}"
            } else {
                apiHistoricoUrl
            }
            val (json, _) = buscarJsonComTimeout(urlConsulta)

            val arrDias = json.optJSONArray("dias_disponiveis")
            val listaDias = mutableListOf<ResumoDiaBD>()
            if (arrDias != null) {
                for (i in 0 until arrDias.length()) {
                    val d = arrDias.getJSONObject(i)
                    listaDias.add(
                        ResumoDiaBD(
                            data = d.optString("data", ""),
                            total = d.optInt("total", 0),
                            vermelho = d.optInt("vermelho", 0),
                            verde = d.optInt("verde", 0)
                        )
                    )
                }
            }
            diasDisponiveis = listaDias

            val detalhe = json.getJSONObject("detalhe_dia")
            if (dataSelecionada == null) {
                dataSelecionada = detalhe.optString("data", "")
            }
            totalDia = detalhe.optInt("total", 0)
            vermelhoDia = detalhe.optInt("vermelho", 0)
            verdeDia = detalhe.optInt("verde", 0)

            val arrHist = detalhe.optJSONArray("historico")
            val listaHist = mutableListOf<RegistroSeparacao>()
            if (arrHist != null) {
                for (i in 0 until arrHist.length()) {
                    val h = arrHist.getJSONObject(i)
                    listaHist.add(
                        RegistroSeparacao(
                            cor = h.optString("cor", "-"),
                            hora = h.optString("hora", "--:--:--"),
                            numeroItem = h.optInt("numero", 0)
                        )
                    )
                }
            }
            historicoDia = listaHist
            erro = null
        } catch (e: Exception) {
            erro = "Erro ao consultar DynamoDB: ${e.message ?: "Timeout"}"
        }
        carregando = false
    }

    val totalCores = (vermelhoDia + verdeDia).coerceAtLeast(1)
    val pctVermelho = if (vermelhoDia + verdeDia > 0) (vermelhoDia * 100) / totalCores else 0
    val pctVerde = if (vermelhoDia + verdeDia > 0) (verdeDia * 100) / totalCores else 0

    val bgEscuro = Color(0xFF060D0B)
    val cardEscuro = Color(0xFF0D1D19)
    val bordaSutil = Color(0xFF1C3830)

    Scaffold(
        containerColor = bgEscuro,
        topBar = {
            TopAppBar(
                title = {
                    Column {
                        Text(
                            "HISTÓRICO DE PRODUÇÃO",
                            color = Color.White,
                            fontSize = 17.sp,
                            fontWeight = FontWeight.ExtraBold
                        )
                        Text(
                            "Amazon DynamoDB • Registros Consolidados",
                            color = Color(0xFF94A3B8),
                            fontSize = 11.sp
                        )
                    }
                },
                actions = {
                    TextButton(onClick = { gatilhoAtualizacao++ }) {
                        Text(
                            "Atualizar",
                            color = Color(0xFF38BDF8),
                            fontWeight = FontWeight.Bold,
                            fontSize = 13.sp
                        )
                    }
                    TextButton(onClick = aoVoltar) {
                        Text(
                            "← Ao Vivo",
                            color = Color(0xFF34D399),
                            fontWeight = FontWeight.Bold,
                            fontSize = 13.sp
                        )
                    }
                },
                colors = TopAppBarDefaults.topAppBarColors(containerColor = bgEscuro)
            )
        }
    ) { paddingValues ->
        LazyColumn(
            modifier = Modifier
                .fillMaxSize()
                .padding(paddingValues)
                .padding(horizontal = 16.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            if (erro != null) {
                item { CardErroRede(erro!!) }
            }

            item {
                Text(
                    "DATAS REGISTRADAS",
                    color = Color(0xFF94A3B8),
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    letterSpacing = 1.sp
                )
                Spacer(modifier = Modifier.height(6.dp))

                if (diasDisponiveis.isEmpty() && !carregando) {
                    Surface(
                        color = cardEscuro,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, bordaSutil),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text(
                            "Nenhum registro encontrado no banco de dados.",
                            color = Color(0xFF94A3B8),
                            fontSize = 12.sp,
                            modifier = Modifier.padding(14.dp)
                        )
                    }
                } else {
                    LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        items(diasDisponiveis) { dia ->
                            val selecionado = dia.data == dataSelecionada
                            Surface(
                                modifier = Modifier.clickable { dataSelecionada = dia.data },
                                color = if (selecionado) Color(0xFF047857) else cardEscuro,
                                shape = RoundedCornerShape(10.dp),
                                border = BorderStroke(
                                    1.dp,
                                    if (selecionado) Color(0xFF34D399) else bordaSutil
                                )
                            ) {
                                Column(modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp)) {
                                    Text(
                                        text = dia.data,
                                        color = Color.White,
                                        fontFamily = FontFamily.Monospace,
                                        fontWeight = FontWeight.Bold,
                                        fontSize = 13.sp
                                    )
                                    Text(
                                        text = "${dia.total} itens",
                                        color = if (selecionado) Color(0xFFD1FAE5) else Color(0xFF94A3B8),
                                        fontSize = 11.sp
                                    )
                                }
                            }
                        }
                    }
                }
            }

            item {
                Surface(
                    color = cardEscuro,
                    shape = RoundedCornerShape(14.dp),
                    border = BorderStroke(1.dp, bordaSutil),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(modifier = Modifier.padding(16.dp)) {
                        Text(
                            "RESUMO DO DIA: ${dataSelecionada ?: "--/--/----"}",
                            color = Color(0xFF34D399),
                            fontFamily = FontFamily.Monospace,
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold
                        )
                        Spacer(modifier = Modifier.height(4.dp))
                        Text(
                            "$totalDia separações",
                            color = Color.White,
                            fontFamily = FontFamily.Monospace,
                            fontSize = 28.sp,
                            fontWeight = FontWeight.Black
                        )
                    }
                }
            }

            item {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    CardCorDestaque(
                        modifier = Modifier.weight(1f),
                        titulo = "CANAL VERMELHO",
                        subtitulo = "Servo 01",
                        valor = vermelhoDia.toString(),
                        porcentagem = "$pctVermelho%",
                        corPrincipal = Color(0xFFEF4444),
                        corFundo = Color(0xFF2A1215)
                    )
                    CardCorDestaque(
                        modifier = Modifier.weight(1f),
                        titulo = "CANAL VERDE",
                        subtitulo = "Servo 02",
                        valor = verdeDia.toString(),
                        porcentagem = "$pctVerde%",
                        corPrincipal = Color(0xFF10B981),
                        corFundo = Color(0xFF0A291E)
                    )
                }
            }

            item {
                Text(
                    "ÚLTIMOS 10 REGISTROS DO DIA",
                    color = Color(0xFF94A3B8),
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    letterSpacing = 1.sp
                )
            }

            if (historicoDia.isEmpty()) {
                item {
                    Surface(
                        color = cardEscuro,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, bordaSutil),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text(
                            if (carregando) "Carregando registros..." else "Sem registros para esta data.",
                            color = Color(0xFF94A3B8),
                            fontSize = 12.sp,
                            modifier = Modifier.padding(16.dp)
                        )
                    }
                }
            } else {
                items(historicoDia.take(10)) { item ->
                    ItemHistoricoCard(item, cardEscuro, bordaSutil)
                }
            }

            item { Spacer(modifier = Modifier.height(20.dp)) }
        }
    }
}

@Composable
fun CardCorDestaque(
    modifier: Modifier = Modifier,
    titulo: String,
    subtitulo: String,
    valor: String,
    porcentagem: String,
    corPrincipal: Color,
    corFundo: Color
) {
    Surface(
        modifier = modifier,
        color = corFundo,
        shape = RoundedCornerShape(14.dp),
        border = BorderStroke(1.dp, corPrincipal.copy(alpha = 0.45f))
    ) {
        Column(modifier = Modifier.padding(16.dp)) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    text = titulo,
                    color = corPrincipal,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.ExtraBold
                )
                Text(
                    text = porcentagem,
                    color = Color.White.copy(alpha = 0.85f),
                    fontFamily = FontFamily.Monospace,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold
                )
            }
            Spacer(modifier = Modifier.height(8.dp))
            Text(
                text = valor,
                color = Color.White,
                fontFamily = FontFamily.Monospace,
                fontSize = 34.sp,
                fontWeight = FontWeight.Black
            )
            Spacer(modifier = Modifier.height(2.dp))
            Text(
                text = subtitulo,
                color = Color(0xFF94A3B8),
                fontFamily = FontFamily.Monospace,
                fontSize = 10.sp
            )
        }
    }
}

@Composable
fun BadgeCorModerno(sigla: String, tamanho: Int) {
    val cor = when (sigla.uppercase()) {
        "V" -> Color(0xFFEF4444)
        "VD", "G" -> Color(0xFF10B981)
        else -> Color(0xFF475569)
    }
    Box(
        modifier = Modifier
            .size(tamanho.dp)
            .background(cor.copy(alpha = 0.18f), CircleShape)
            .padding(3.dp)
            .background(cor, CircleShape),
        contentAlignment = Alignment.Center
    ) {
        Text(
            text = sigla,
            color = Color.White,
            fontFamily = FontFamily.Monospace,
            fontSize = (tamanho * 0.34).sp,
            fontWeight = FontWeight.Bold
        )
    }
}

fun nomeCor(sigla: String): String = when (sigla.uppercase()) {
    "V" -> "Vermelho"
    "VD", "G" -> "Verde"
    else -> "Aguardando"
}