example_lua_consumer = {}

function example_lua_consumer.consume()
	local _conf = zpt.config()

    assert(zpt.wait_for_endpoint("POST", "/test_plugin"),
           "REST API didn't become available")
    
    local _request = zpt.make_request("tcp")
    _request.performative = "POST"
    _request.uri = _conf.rest.prefix .. "/test_plugin"
    _request.body = {
       name = "client",
       date = "2026-01-01T00:00:00.000",
    }
    
    local _reply = zpt.call(_request)
    zpt.set_global("received", _reply.body)

	zpt.log("Received message: ", zpt.get_global("received"))
end

return example_lua_consumer
